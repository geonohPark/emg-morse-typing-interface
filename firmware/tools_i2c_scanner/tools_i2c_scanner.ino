/*
 * I2C 주소 스캐너
 * --------------------------------------------------
 * LCD가 안 나올 때 I2C 주소를 확인하는 진단용 스케치.
 * 배선: LCD VCC->5V, GND->GND, SDA->A4, SCL->A5
 * 사용: 업로드 후 [시리얼 모니터] 115200 으로 열기
 *
 * -> "I2C device found at 0x27" 같은 줄이 뜨면 그 주소를
 *    디코더 코드의 lcd(0x__, 16, 2) 에 넣으면 됩니다.
 * -> "No I2C devices found" 가 뜨면 배선(SDA/SCL/전원) 문제입니다.
 */

#include <Wire.h>

void setup() {
  Wire.begin();
  Serial.begin(115200);
  while (!Serial);
  Serial.println("\nI2C Scanner 시작...");
}

void loop() {
  byte count = 0;
  Serial.println("스캔 중...");
  for (byte addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print("I2C device found at 0x");
      if (addr < 16) Serial.print("0");
      Serial.println(addr, HEX);
      count++;
    }
  }
  if (count == 0) Serial.println("No I2C devices found (배선 확인!)");
  else Serial.println("스캔 완료.");
  Serial.println();
  delay(3000);
}
