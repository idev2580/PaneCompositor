# 개발 요청 44: 상단 바 네트워크 상태, 빠른 설정 버튼에 연결 정보 표시

## 사용자 요구 (원문)

- "UI도 개선해와. 이제 그냥 "Controls" 버튼이 아니라 GNOME 우측 상단처럼 네트워크 상태가 떠야 해. 당연하지만 Wifi 버튼도 연결되어 있으면 연결된 네트워크 이름 작게 떠야 하고. Bluetooth도 연결된 거 있으면 몇 개 연결되었는지 떠야 하고."
- "당연하지만 Quick Control 옆에 Close 버튼도 제거해야 한다."

## 구현 계획

1. 상단 바의 "Controls" 글자 버튼을 Wi-Fi 상태 아이콘 버튼으로 바꾼다(`ui/WifiStatusIcon.qml`, Canvas로 그림).
   상태: 연결됨(신호 세기 0~3칸), 연결 중(깜빡임), 끊김, 꺼짐/장치 없음. 누르면 지금처럼 빠른 설정 패널을 연다.
2. `NetworkControl`에 `activeStrength`(현재 연결 신호 세기, `GetActiveNetwork`의 `strength`)를 추가한다.
3. 빠른 설정 Wi-Fi 버튼: 연결되어 있으면 아래에 SSID를 작게, 연결 중이면 "Connecting to <SSID>…".
4. `BluetoothControl`에 `connectedCount`(연결된 장치 수)를 추가하고, Bluetooth 버튼 아래에 "<n> connected"를 작게 표시(0이면 숨김).
5. "Quick Controls" 제목 옆 Close 버튼 삭제. 패널은 빈 곳을 누르거나 상단 바 버튼으로 닫는다.
6. 결정은 `docs/design/ControlPanel.md` D25~D27에 기록.
