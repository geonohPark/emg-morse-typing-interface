/*
 * EMG 모스부호 디코더 (I2C 1602 LCD 출력) - 강도 기반
 * ============================================================
 * 회로:  정류단 출력 -> A0 ,  회로 GND -> 아두이노 GND (공통접지 필수)
 * LCD :  VCC->5V , GND->GND , SDA->A4 , SCL->A5  (Arduino Uno)
 *
 * 동작:  한 번 힘줄 때의 "최대 세기(peak)"로 단/장 결정
 *          - 적당히 힘주면(peak < 강도경계)  = 단(.)
 *          - 세게  힘주면(peak >= 강도경계)  = 장(-)
 *        쉼이 길면 글자 확정 (띄어쓰기 없음 - 글자만 이어붙음)
 *        LCD 윗줄 = 디코딩된 글자(스크롤), 아랫줄 = 입력 중인 부호
 *
 * ★ 라이브러리: [라이브러리 매니저]에서 "LiquidCrystal I2C"
 *   (Frank de Brabander) 설치 필요.
 * ★ 주소: 보통 0x27, 화면이 안 나오면 0x3F 로 바꿔보세요.
 * ============================================================
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ===== 튜닝 상수 (실측에 맞춰 조정) =====
const int   EMG_PIN = A0;
const float VREF    = 5.0;
const int   ADC_MAX = 1023;

// --- 임계값 ---
const float TH_ON     = 1.0;   // 수축 "시작" 감지. 노이즈로 오작동하면 더 올리기
const float TH_OFF    = 0.7;   // 수축 "끝" 감지
const float TH_STRONG = 2.5;   // 강도 경계: peak >= 이 값 -> 장(-), 미만 -> 단(.)

// --- 타이밍(ms): 글자 구분용 ---
const unsigned long MIN_ACTIVE_MS = 100;   // 이보다 짧은 수축은 잡음으로 무시
const unsigned long LETTER_GAP_MS = 800;   // 쉼이 이보다 길면 글자 확정

const int N_AVG = 16;          // 이동평균 평활 샘플 수 (클수록 노이즈에 강함)
const int TEXT_MAX = 120;      // 문장 버퍼 최대 길이

// ===== 객체 / 상태 =====
LiquidCrystal_I2C lcd(0x3C, 16, 2);   // I2C 스캐너로 확인한 주소

int  buf[N_AVG]; int idx = 0; long sum = 0;

bool active = false;
unsigned long activeStart = 0;
unsigned long lastRelease = 0;
float peakV = 0;               // 현재 수축의 최대 세기
String symbol = "";            // 입력 중인 . - 시퀀스
String text   = "";            // 디코딩된 글자들
bool letterDone = true;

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

char decode(const String &s) {
  for (int i = 0; i < TABLE_N; i++)
    if (s == TABLE[i].code) return TABLE[i].ch;
  return '?';
}

// ===== LCD 출력: 윗줄=글자(스크롤), 아랫줄=입력중 부호 =====
void showLCD() {
  String v = text;
  if (v.length() > 16) v = v.substring(v.length() - 16);  // 최근 16글자
  while (v.length() < 16) v += ' ';
  lcd.setCursor(0, 0); lcd.print(v);

  String s = symbol;
  if (s.length() > 16) s = s.substring(s.length() - 16);
  while (s.length() < 16) s += ' ';
  lcd.setCursor(0, 1); lcd.print(s);
}

float readEnvelope() {
  int raw = analogRead(EMG_PIN);
  sum -= buf[idx]; buf[idx] = raw; sum += raw;
  idx = (idx + 1) % N_AVG;
  return (sum / (float)N_AVG) * VREF / ADC_MAX;
}

void setup() {
  Serial.begin(115200);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.print("EMG Morse ready");
  for (int i = 0; i < N_AVG; i++) buf[i] = 0;
  delay(1200);
  lcd.clear();
  showLCD();
}

void loop() {
  float env = readEnvelope();
  unsigned long now = millis();

  // --- 엣지 검출 + 피크 추적 (히스테리시스) ---
  if (!active && env > TH_ON) {                // 수축 시작
    active = true;
    activeStart = now;
    peakV = env;
  }
  else if (active) {
    if (env > peakV) peakV = env;              // 최대 세기 갱신
    if (env < TH_OFF) {                        // 수축 끝
      active = false;
      unsigned long dur = now - activeStart;
      if (dur >= MIN_ACTIVE_MS) {
        char mark = (peakV >= TH_STRONG) ? '-' : '.';
        symbol += mark;
        letterDone = false;
        Serial.print(mark);                    // 튜닝용: 시리얼에도 부호+피크
        Serial.print('('); Serial.print(peakV, 1); Serial.print(F("V) "));
        showLCD();
      }
      lastRelease = now;
    }
  }

  // --- 쉼(gap) 처리: 글자 확정 (띄어쓰기 없음) ---
  if (!active && !letterDone && symbol.length() > 0) {
    if (now - lastRelease > LETTER_GAP_MS) {
      char c = decode(symbol);
      text += c;
      if (text.length() > TEXT_MAX) text = text.substring(text.length() - TEXT_MAX);
      Serial.print(F("= ")); Serial.println(c);
      symbol = "";
      letterDone = true;
      showLCD();
    }
  }
}
