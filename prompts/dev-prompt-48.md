# 개발 요청 48: 빠른 설정 코드 재검토와 잠재 문제 수정

## 사용자 요구 (원문)

- "그리고 무조건 코드 재검토해서 잠재적 문제 다 찾아내고 다 고치고 나서 보고해."
- "프로젝트 지침에도 넣어. 검토 서브에이전트 3개 이상 띄워서 전부 다른 방향성으로 검토시키라고."

## 진행 방법

1. 검토 서브에이전트 3개를 서로 다른 방향으로 띄운다.
   - UI 상태
   - D-Bus·동시성·수명
   - KDE(plasma-nm, plasma-pa, bluedevil, powerdevil) 동작 비교
2. 지적 사항을 코드와 라이브러리 소스로 확인하고 고친다.
3. 빌드하고 ctest와 UI 테스트를 돌린 뒤, 다시 3개 방향으로 검토한다. 지적이 남지 않을 때까지 반복한다(이번에는 4차까지).
4. 결정은 `docs/design/ControlPanel.md` D31~D40에 기록한다. 사용자 결정이 필요한 항목은 "미결 사항"에 두고 따로 묻는다.

## 범위

- 셸:
  - `ControlPanel.qml`, `DeviceSlider.qml`, `WifiPage.qml`, `BluetoothPage.qml`
  - `AudioControl`, `BrightnessControl`, `BluetoothControl`
- 데몬:
  - `WifiSecretAgent`, `WifiStoredSecrets`, `NetworkService`
  - `PairingAgent`, `BluetoothService`
  - `PulseAudioClient`, `AudioService`
  - `BacklightDevice`, `BrightnessScale`, `DdcClient`
  - `SensorMonitor`, `Daemon`
- 테스트:
  - `tst_shell.qml`: 토글, 장치 메뉴, 엔터프라이즈/개방 네트워크, Wi-Fi 비밀번호 규칙, 페어링 코드
  - `BrightnessScaleTest`: 최솟값 대응
  - `WifiStoredSecretsTest`
