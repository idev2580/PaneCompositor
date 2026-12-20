# 개발 요청 47: 저장된 Wi-Fi 비밀번호 읽기 수정, 슬라이더 초기값 버그

## 사용자 요구 (원문)

- "3번 빼고 5번 빼고 안먹혔어. 블루투스는 확인을 안했다 쳐도 와이파이는 구현이 그냥 틀렸어."
- "그리고 볼륨하고 밝기도 구현 틀렸어. 왜 틀렸다고 하는지는 너가 원인을 찾아봐."
- "밝기랑 볼륨 제어는 되는데 컨트롤 패널 UI가 틀렸다고"
- "사소하다면 한없이 사소하고 중대하다면 한없이 중대한 이슈야."
- "초기값"

## 원인

1. Wi-Fi: QtKeychain(0.18.0 `keychain_unix.cpp` `detectKeyringBackend`)은 `XDG_CURRENT_DESKTOP`이 KDE가 아니면 Secret Service(libsecret)를 먼저 고른다. Pane은 이 값을 설정하지 않는다. 태블릿에서 데몬이 gnome-keyring-daemon을 깨워(05:28:31 시작, `org.freedesktop.secrets` 소유) 거기서 찾았고, Plasma 비밀번호가 있는 KWallet(kwalletd6)은 실행되지 않았다.
2. 슬라이더: `DeviceSlider.qml`의 `Binding on value { when: !slider.pressed }`가 기본 restoreMode(RestoreBindingOrValue)라, 누르는 순간 바인딩 이전 값(Slider 초기값 0)으로 되돌아간다. 테스트로 재현: 첫 터치 시 value 0.5 → 0.

## 구현 계획

1. 데몬 main에서 `QTKEYCHAIN_BACKEND`가 비어 있으면 `kwallet6`으로 지정.
2. `Binding`에 `restoreMode: Binding.RestoreNone`. 회귀 테스트 `test_sliderKeepsLevelOnTouch`.
3. 결정은 `docs/design/ControlPanel.md` D29, D30에 기록.
