/*
 * EMG 모스부호 - 1단계: 신호 관찰 & 임계값 보정
 * --------------------------------------------------
 * 목적: 정류단 출력을 아두이노로 읽어서 Serial Plotter로 파형을 보고,
 *       "힘 안 줄 때(휴식)"와 "힘 줄 때(수축)" 레벨을 확인해
 *       threshold(임계 전압)를 정하는 단계.
 *
 * 보드: Arduino Uno / Nano (5V, 10bit ADC) 기준
 * 배선: 정류단 출력 -> A0,  회로 GND -> 아두이노 GND (공통접지 필수!)
 *
 * 사용법:
 *   1) 업로드 후 [툴 > 시리얼 플로터] 열기 (보드레이트 115200)
 *   2) 팔에 힘 빼고 baseline(바닥) 관찰  -> 거의 0 근처
 *   3) 주먹 꽉 쥐고 peak(봉우리) 관찰    -> 3~4V 근처
 *   4) 그 사이 적당한 값을 threshold로 메모 (예: 1.5V)
 */

const int   EMG_PIN   = A0;     // 정류단 출력 연결 핀
const float VREF      = 5.0;    // 아두이노 ADC 기준전압 (Uno=5V)
const int   ADC_MAX   = 1023;   // 10bit

// --- 간단한 이동평균(노이즈 살짝 평활) ---
const int   N_AVG     = 8;      // 평균 낼 샘플 수
int   buf[N_AVG];
int   idx = 0;
long  sum = 0;

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < N_AVG; i++) buf[i] = 0;
}

void loop() {
  int raw = analogRead(EMG_PIN);          // 0 ~ 1023

  // 이동평균 갱신
  sum -= buf[idx];
  buf[idx] = raw;
  sum += raw;
  idx = (idx + 1) % N_AVG;
  int avg = sum / N_AVG;

  float volts = avg * VREF / ADC_MAX;     // 전압으로 환산

  // Serial Plotter용 출력 (전압 1개 채널)
  Serial.println(volts, 3);

  delay(5);                                // 약 200Hz 샘플링
}
