# EMG Morse Typing Interface

> 주먹을 쥐는 근전도(EMG) 신호만으로 모스부호를 입력해 글자를 타이핑하는 보조 입력 장치

**경희대학교 응용전자회로실험 프로젝트 (2026.06)** · 2인 팀 (남영재, 박건오)

<p align="center">
  <img src="assets/demo_hello.gif" width="320" alt="EMG Morse demo">
  &nbsp;&nbsp;
  <img src="assets/demo_photo.jpg" width="440" alt="OLED shows HELLO WORLD"><br>
  <sub>왼쪽: 전완에 전극을 붙이고 주먹을 쥐어 입력하는 장면 (3배속). 오른쪽: 근전도만으로 입력한 "HELLO WORLD" (띄어쓰기는 길게 쥐어서 입력).</sub>
</p>

---

## Overview

손가락을 움직이기 어려운 사람도 **주먹을 쥐는 동작 하나로** 글자를 입력할 수 있는 장치를 만들었습니다.
전완 굴근에서 표면 근전도를 측정하고, 아날로그 회로로 증폭·필터링한 뒤, 아두이노가 수축 패턴을 모스부호로 해석해 화면에 글자를 출력합니다.

```
전극 3개 (전완 굴근)
   → 계측 증폭기 (AD620, ×50)
   → LPF (fc ≈ 500 Hz) → HPF (fc ≈ 10 Hz) → Notch (60 Hz 전원 잡음 제거)
   → 비반전 증폭 (×15) → 브리지 정류
   → Arduino Uno (A0) → 모스 디코딩 → OLED / LCD / 시리얼 출력
```

## Highlights

- **아날로그 신호 처리 체인 설계:** EMG 유효 대역(20–500 Hz)만 남기도록 계측 증폭기, 대역통과 필터, 60 Hz 노치 필터, 증폭, 정류를 직접 설계하고 OrCAD PSpice로 단계별 검증했습니다.
- **강도 기반 단/장 판별:** 처음에는 수축 **시간**으로 단(·)/장(−)을 구분하려 했지만, 장을 입력할 때마다 오래 힘을 줘야 해서 **근육 피로**가 쌓였습니다. 그래서 한 번 수축할 때의 **최대 세기**로 구분하도록 바꿨습니다. 약하게 쥐면 단, 세게 쥐면 장, 길게 쥐면 띄어쓰기입니다.
- **잡음에 강한 검출:** 수축 시작(1.0 V)과 끝(0.7 V)에 서로 다른 임계값을 두어(히스테리시스) 경계 근처의 떨림으로 입력이 여러 번 들어가지 않게 했고, 100 ms보다 짧은 수축은 무시합니다.
- **임베디드 메모리 관리:** Arduino Uno의 작은 RAM에서 오래 동작하도록 `String` 대신 고정 크기 배열만 사용했습니다.

## My Role

- **펌웨어 전체를 직접 작성했습니다:** 신호 보정, 강도 기반 모스 디코딩, LCD·OLED·시리얼 출력, 단/장 임계값 결정
- 사전 조사, 회로 설계, PSpice 시뮬레이션, 실험·납땜, 발표 자료는 팀원과 나누어 진행했습니다.

## Circuit

전체 회로

![Full circuit](circuit/13_full_circuit.png)

| 단계 | 회로 | 시뮬레이션 |
|---|---|---|
| 계측 증폭기 (AD620, ×50) | <img src="circuit/01_ia_schematic.png" width="300"> | <img src="circuit/02_ia_sim.png" width="300"> |
| LPF (fc ≈ 500 Hz) | <img src="circuit/03_lpf_schematic.png" width="300"> | <img src="circuit/04_lpf_response.png" width="300"> |
| HPF (fc ≈ 10 Hz) | <img src="circuit/05_hpf_schematic.png" width="300"> | <img src="circuit/06_hpf_response.png" width="300"> |
| LPF + HPF (대역통과) | | <img src="circuit/07_bandpass_response.png" width="300"> |
| Notch (60 Hz, Twin-T) | <img src="circuit/08_notch_schematic.png" width="300"> | <img src="circuit/09_notch_response.png" width="300"> |
| 비반전 증폭 + 브리지 정류 | <img src="circuit/10_amp_schematic.png" width="300"> <img src="circuit/11_rectifier_schematic.png" width="300"> | <img src="circuit/12_amp_rectifier_sim.png" width="300"> |

주요 부품: AD620 (계측 증폭기), TL082 · uA741 (OP-amp), 1N4148 (정류 다이오드), Arduino Uno R3, SSD1306 OLED / 1602 I2C LCD

### 실제 구현: 브레드보드 → 만능기판

시뮬레이션으로 확인한 회로를 먼저 **브레드보드에 단계별로 구성**하고, 각 단의 출력을 오실로스코프로 확인했습니다. 동작을 확인한 뒤 같은 회로를 **만능기판에 납땜**해 크기를 줄이고 접촉 불량을 없앴습니다.

<table>
  <tr>
    <td align="center"><img src="assets/hardware_breadboard.jpg" width="400"></td>
    <td align="center"><img src="assets/hardware_perfboard.jpg" width="400"></td>
  </tr>
  <tr>
    <td align="center"><sub>① 브레드보드 시제품. 단계별로 오실로스코프 프로브를 대어 파형을 확인</sub></td>
    <td align="center"><sub>② 만능기판 납땜 완성본. 계측 증폭기·필터·증폭단 IC와 아래쪽 브리지 정류부</sub></td>
  </tr>
</table>

## Firmware

펌웨어는 단계별로 나뉘어 있습니다. 1단계로 신호 레벨을 확인해 임계값을 정한 뒤, 원하는 출력 장치에 맞는 디코더를 올립니다.

| 스케치 | 용도 |
|---|---|
| [01_calibrate](firmware/01_calibrate/01_calibrate.ino) | 시리얼 플로터로 휴식·수축 전압을 보고 임계값 결정 |
| [02_lcd](firmware/02_lcd/02_lcd.ino) | 디코딩 결과를 1602 I2C LCD에 출력 |
| [03_serial](firmware/03_serial/03_serial.ino) | 디코딩 결과를 시리얼 모니터에 출력 (배선이 가장 간단) |
| [04_oled](firmware/04_oled/04_oled.ino) | **최종 버전.** SSD1306 OLED 출력, 길게 쥐면 띄어쓰기 |
| [tools_i2c_scanner](firmware/tools_i2c_scanner/tools_i2c_scanner.ino) | 디스플레이 I2C 주소 확인 |

### 디코딩 방식 (04_oled)

```
정류 출력 → 이동평균(16샘플)으로 포락선 추출
  ├─ 포락선 > 1.0 V        → 수축 시작, 최대값 추적
  └─ 포락선 < 0.7 V        → 수축 끝
        ├─ 2.5초 이상 유지  → 띄어쓰기
        ├─ 100 ms 미만      → 잡음으로 무시
        └─ 그 외            → 최대값 ≥ 2.5 V 이면 장(−), 아니면 단(·)
쉼이 1.2초 넘게 이어지면 → 지금까지의 부호를 글자로 확정 (A–Z, 0–9)
```

### 실행

1. 정류단 출력을 Arduino `A0`에, 회로 GND를 Arduino GND에 연결합니다 (공통 접지 필수).
2. OLED는 `SDA → A4`, `SCL → A5`에 연결하고, 라이브러리 매니저에서 `Adafruit SSD1306`, `Adafruit GFX Library`를 설치합니다.
3. `01_calibrate`로 본인 신호 레벨을 확인한 뒤 `04_oled`의 `TH_ON`, `TH_OFF`, `TH_STRONG` 값을 조정합니다.

## Results

- 전완 굴근의 근전도만으로 띄어쓰기를 포함한 **"HELLO WORLD"를 입력**하는 데 성공했습니다 (위 시연 사진·영상).
- OLED 윗줄에 실시간 포락선 전압과 입력 중인 부호(예: `3.2V >>-`)가 표시되어, 사용자가 자기 힘 조절을 보면서 입력할 수 있습니다.

### 어려웠던 점: 단/장을 가르는 강도 임계값 정하기

세기로 단·장을 구분하려면 "적당히 쥔 것"과 "세게 쥔 것"을 가르는 경계를 정해야 하는데, 이 값은 사람마다, 전극 위치마다 달랐습니다. 그래서 펌웨어를 단계별로 나눴습니다.

1. [01_calibrate](firmware/01_calibrate/01_calibrate.ino)로 휴식 상태와 주먹을 쥔 상태의 정류 출력을 시리얼 플로터에서 직접 관찰합니다 (휴식 ≈ 0 V, 강한 수축 ≈ 3–4 V).
2. 관찰한 값으로 수축 감지 임계값(1.0 V / 0.7 V)과 단·장 경계(2.5 V)를 정합니다.
3. 디코더의 OLED 윗줄에 실시간 전압을 띄워, 사용자도 자기 힘이 경계를 넘었는지 보면서 입력할 수 있게 했습니다.

## Tech Stack

OrCAD PSpice · Analog circuit design (instrumentation amplifier, active filters, notch filter, rectifier) · Arduino (C++) · I2C (SSD1306 OLED, 1602 LCD)

## Documents

- [제안 발표 자료](docs/proposal_presentation.pdf)
