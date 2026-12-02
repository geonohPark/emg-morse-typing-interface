/*
 * EMG 모스부호 디코더 - OLED(SSD1306) 출력, 강도 기반
 * (String 미사용 - 고정 배열로 메모리 안정화)
 * ============================================================
 * 회로:  정류단 출력 -> A0 ,  회로 GND -> 아두이노 GND (공통접지 필수)
 * OLED:  VCC->5V , GND->GND , SDA->A4 , SCL->A5  (Arduino Uno, I2C 0x3C)
 *
 * ★ 라이브러리: "Adafruit SSD1306" + "Adafruit GFX Library"
 * ★ 화면 크기: 글자가 잘리면 SCREEN_HEIGHT 를 64 <-> 32 바꿔보세요!
 * ============================================================
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 32        // ★ 글자 잘리면 64 로 바꿔보기 (반대도)
#define OLED_ADDR     0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ===== 튜닝 상수 =====
const int   EMG_PIN = A0;
const float VREF    = 5.0;
const int   ADC_MAX = 1023;

const float TH_ON     = 1.0;   // 수축 시작 감지 (노이즈로 오작동하면 더 올리기)
const float TH_OFF    = 0.7;   // 수축 끝 감지
const float TH_STRONG = 2.5;   // peak >= 이 값 -> 장(-), 미만 -> 단(.)

const unsigned long MIN_ACTIVE_MS = 100;   // 이보다 짧은 수축은 무시
const unsigned long LETTER_GAP_MS = 1200;  // 쉼이 이보다 길면 글자 확정 (늘릴수록 입력 여유 ↑)
const unsigned long HOLD_MS       = 2500;  // 이보다 길게 꾹 누르면 = 띄어쓰기 (장과 헷갈리면 더 키우기)

const int N_AVG = 16;
const int VISIBLE = (SCREEN_HEIGHT >= 64) ? 120 : 60;   // 화면에 보일 글자 수

// ===== 상태 (모두 고정 배열 - 메모리 조각 없음) =====
int  buf[N_AVG]; int idx = 0; long sum = 0;
bool active = false;
unsigned long activeStart = 0, lastRelease = 0, lastDraw = 0;
float peakV = 0, lastEnv = 0;

char  symbol[8]; byte symLen = 0;        // 입력 중인 . - 시퀀스
char  text[150]; int  textLen = 0;       // 디코딩된 글자들
bool  letterDone = true;

// ===== 모스 테이블 =====
struct M { const char* code; char ch; };
const M TABLE[] = {
  {".-",'A'},{"-...",'B'},{"-.-.",'C'},{"-..",'D'},{".",'E'},
  {"..-.",'F'},{"--.",'G'},{"....",'H'},{"..",'I'},{".---",'J'},
  {"-.-",'K'},{".-..",'L'},{"--",'M'},{"-.",'N'},{"---",'O'},
  {".--.",'P'},{"--.-",'Q'},{".-.",'R'},{"...",'S'},{"-",'T'},
  {"..-",'U'},{"...-",'V'},{".--",'W'},{"-..-",'X'},{"-.--",'Y'},
  {"--..",'Z'},
  {"-----",'0'},{".----",'1'},{"..---",'2'},{"...--",'3'},{"....-",'4'},
  {".....",'5'},{"-....",'6'},{"--...",'7'},{"---..",'8'},{"----.",'9'}
};
const int TABLE_N = sizeof(TABLE) / sizeof(TABLE[0]);

char decode(const char *s) {
  for (int i = 0; i < TABLE_N; i++)
    if (strcmp(s, TABLE[i].code) == 0) return TABLE[i].ch;
  return '?';
}

void addText(char c) {
  if (textLen >= (int)sizeof(text) - 1) {       // 꽉 차면 맨 앞 한 글자 버림
    memmove(text, text + 1, textLen - 1);
    textLen--;
  }
  text[textLen++] = c;
  text[textLen] = '\0';
}

void showOLED() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  // 윗줄: 실시간 전압 + 입력 중 부호 (항상 보임 = 켜져있다는 표시)
  display.setCursor(0, 0);
  display.print(lastEnv, 1);
  display.print("V ");
  if (active && (millis() - activeStart) >= HOLD_MS) {
    display.print("SPACE");                  // 꾹 누르는 중 = 띄어쓰기 예고
  } else {
    display.print(active ? ">>" : "  ");
    display.print(symbol);
  }
  display.drawLine(0, 10, SCREEN_WIDTH, 10, SSD1306_WHITE);

  // 본문: 디코딩된 글자 (최근 VISIBLE자, 자동 줄바꿈)
  const char *v = text;
  if (textLen > VISIBLE) v = text + (textLen - VISIBLE);
  display.setCursor(0, 14);
  display.print(v);

  display.display();
}

float readEnvelope() {
  int raw = analogRead(EMG_PIN);
  sum -= buf[idx]; buf[idx] = raw; sum += raw;
  idx = (idx + 1) % N_AVG;
  return (sum / (float)N_AVG) * VREF / ADC_MAX;
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < N_AVG; i++) buf[i] = 0;
  symbol[0] = '\0';
  text[0]   = '\0';

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println(F("OLED 초기화 실패 - 주소/배선 확인"));
    while (true);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(F("EMG Morse ready"));
  display.display();
  delay(1200);
  showOLED();
}

void loop() {
  float env = readEnvelope();
  lastEnv = env;
  unsigned long now = millis();

  // --- 엣지 검출 + 피크 추적 ---
  if (!active && env > TH_ON) {
    active = true; activeStart = now; peakV = env;
  }
  else if (active) {
    if (env > peakV) peakV = env;
    if (env < TH_OFF) {
      active = false;
      unsigned long dur = now - activeStart;

      if (dur >= HOLD_MS) {
        // 길게 꾹 누름 = 띄어쓰기 (먼저 입력 중인 글자가 있으면 확정)
        if (symLen > 0) { addText(decode(symbol)); symLen = 0; symbol[0] = '\0'; }
        addText(' ');
        letterDone = true;
        Serial.println(F(" [SPACE]"));
        showOLED();
      }
      else if (dur >= MIN_ACTIVE_MS && symLen < (byte)(sizeof(symbol) - 1)) {
        // 일반 단/장
        char mark = (peakV >= TH_STRONG) ? '-' : '.';
        symbol[symLen++] = mark;
        symbol[symLen] = '\0';
        letterDone = false;
        Serial.print(mark);
        Serial.print('('); Serial.print(peakV, 1); Serial.print(F("V) "));
        showOLED();
      }
      lastRelease = now;
    }
  }

  // --- 글자 확정 (띄어쓰기 없음) ---
  if (!active && !letterDone && symLen > 0) {
    if (now - lastRelease > LETTER_GAP_MS) {
      char c = decode(symbol);
      addText(c);
      Serial.print(F("= ")); Serial.println(c);
      symLen = 0; symbol[0] = '\0';
      letterDone = true;
      showOLED();
    }
  }

  // --- 화면 주기적 갱신 ---
  if (now - lastDraw > 250) {
    showOLED();
    lastDraw = now;
  }
}
