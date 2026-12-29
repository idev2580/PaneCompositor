# org.pane.Compositor.Inputs (컴포지터)

- 버스: 세션 버스. 세션 버스가 없으면 D-Bus 없이도 컴포지터는 계속 동작한다.
- 서비스: `org.pane.Compositor.Inputs` (Display와 별개 이름: sd-bus 연결 하나가
  잘 알려진 이름 하나만 소유하므로 `org.pane.Compositor`를 공유할 수 없다)
- 경로: `/org/pane/Compositor/Inputs`
- 구현: `compositor/src/InputDbus.cpp` (sd-bus, Wayland 이벤트 루프에서 직접 구동. 스레드 없음)

## 메서드

### GetTapToClick

- 시그니처: `GetTapToClick() → b`
- 전역 탭투클릭 설정값을 반환한다. 기본값 `true`.

### SetTapToClick

- 시그니처: `SetTapToClick(b enabled) → b`
- 전역 탭투클릭을 켜고 끈다. 탭을 지원하는 모든 터치패드에 즉시 적용한다
  (1핑거=좌클릭, 2핑거=우클릭 LRM 맵). 항상 `true`.
- 적용 후 `TapToClickChanged`를 방출한다.

### Natural scrolling

- `GetTouchpadNaturalScroll() → b`, `SetTouchpadNaturalScroll(b enabled) → b`
- `GetMouseNaturalScroll() → b`, `SetMouseNaturalScroll(b enabled) → b`
- 기본값은 각각 false. 지원하는 장치에 즉시 적용하며 새로 연결된 장치에도 적용한다.
- 각각 `TouchpadNaturalScrollChanged()`, `MouseNaturalScrollChanged()`를 방출한다.
- org.pane.Settings.Inputs의 같은 메서드로 설정하면 inputs 아래
  `touchpad_natural_scroll`, `mouse_natural_scroll`로 저장하고 시작 시 복원한다.

### GetVirtualKeyboard / SetVirtualKeyboard

- 시그니처: `GetVirtualKeyboard() → s`, `SetVirtualKeyboard(s desktopPath) → b`
- `X-KDE-Wayland-VirtualKeyboard=true`가 선언된 `.desktop` 파일 경로(`""` = 없음)를 조회하거나 해당 입력기 프로세스를 실행/전환/중지한다.

### GetOskMode / SetOskMode / GetOskVisible / GetHasPhysicalKeyboard

- 시그니처: `GetOskMode() → s`, `SetOskMode(s mode) → b`, `GetOskVisible() → b`, `GetHasPhysicalKeyboard() → b`
- OSK 모드(`"disabled"` / `"auto"` / `"enabled"` / `"pinned"`, 기본 `"auto"`), 현재 OSK 표시 여부, 물리 키보드 연결 여부를 조회/변경한다.

### GetKeyRemaps / SetKeyRemaps

- 시그니처: `GetKeyRemaps() → a{sv}`, `SetKeyRemaps(a{sv} remaps) → b`
- 물리 키보드 XKB 키 리매핑 맵(예: `{"RALT": "Hangul"}`)을 조회하거나 모든 물리 키보드와 활성 IME `keyboard_grab`에 즉시 적용한다. 유효하지 않은 키코드명 또는 키심 이름이 포함되면 `false`를 반환한다.

## 시그널

### TapToClickChanged

- 시그니처: `TapToClickChanged()`
- `SetTapToClick`으로 값이 바뀔 때마다 방출한다.

### VirtualKeyboardChanged

- 시그니처: `VirtualKeyboardChanged()`
- `SetVirtualKeyboard`로 입력기가 바뀔 때마다 방출한다.

### OskModeChanged / OskVisibleChanged / HasPhysicalKeyboardChanged

- 시그니처: `OskModeChanged()`, `OskVisibleChanged(b visible)`, `HasPhysicalKeyboardChanged(b present)`
- OSK 모드·표시 여부·물리 키보드 연결 상태가 바뀔 때 방출한다. `pane-osk`는 `OskVisibleChanged`를 구독해 표시/숨김을 전환한다.

### KeyRemapsChanged

- 시그니처: `KeyRemapsChanged()`
- `SetKeyRemaps`가 성공했을 때 방출한다.

### MediaKey

- 시그니처: `MediaKey(s action)`
- 볼륨/밝기 미디어 키가 눌렸을 때 방출한다 (`"volume_up"`, `"volume_down"`, `"volume_mute"`, `"brightness_up"`, `"brightness_down"`). `settings-daemon`이 구독해 5% 단위로 오디오/밝기를 조절한다.
