# org.pane.Settings.Inputs (settings-daemon)

- 버스: 세션 버스.
- 서비스: `org.pane.Settings`
- 경로: `/org/pane/Settings/Inputs`
- 구현: `settings-daemon/` (QtDBus, `QCoreApplication` 기반)
- 역할: application의 변경을 받아 JSON `inputs` 섹션에 저장하고, 컴포지터
  Inputs D-Bus로 적용을 전달한다. 전역 정책이며 장치별 설정은 아니다.

## 메서드

### GetTapToClick

- 시그니처: `GetTapToClick() → b`
- 컴포지터 실시간 값을 반환한다. 컴포지터에 닿지 않으면 저장값(없으면 `true`).

### SetTapToClick

- 시그니처: `SetTapToClick(b enabled) → b`
- 순서: JSON 저장 먼저, 컴포지터에 적용 요청.
- 반환: 컴포지터 적용 성공 시 `true`. 성공하면 `TapToClickChanged`를 방출한다.

### GetVirtualKeyboard / SetVirtualKeyboard / ListVirtualKeyboards

- 시그니처: `GetVirtualKeyboard() → s`, `SetVirtualKeyboard(s desktopPath) → b`, `ListVirtualKeyboards() → aa{sv}`
- 설치된 `X-KDE-Wayland-VirtualKeyboard=true` `.desktop` 목록(`id`, `name`)을 조회하고, 선택된 입력기를 JSON `inputs.virtual_keyboard`에 저장 후 컴포지터에 적용한다.

### GetOskMode / SetOskMode / GetHasPhysicalKeyboard

- 시그니처: `GetOskMode() → s`, `SetOskMode(s mode) → b`, `GetHasPhysicalKeyboard() → b`
- OSK 모드(`"disabled"` / `"auto"` / `"enabled"` / `"pinned"`, 기본 `"auto"`)를 JSON `inputs.osk_mode`에 저장하고 컴포지터에 적용한다.

### GetKeyRemaps / SetKeyRemaps

- 시그니처: `GetKeyRemaps() → a{sv}`, `SetKeyRemaps(a{sv} remaps) → b`
- 물리 키보드 키 리매핑 맵을 컴포지터에 적용하고 성공 시 JSON `inputs.key_remaps`에 저장한다.

## 시그널

### TapToClickChanged / VirtualKeyboardChanged / OskModeChanged / HasPhysicalKeyboardChanged / KeyRemapsChanged

- 시그니처: `TapToClickChanged()`, `VirtualKeyboardChanged()`, `OskModeChanged()`, `HasPhysicalKeyboardChanged(b present)`, `KeyRemapsChanged()`
- 컴포지터 신호를 그대로 전달(프록시)한다.
