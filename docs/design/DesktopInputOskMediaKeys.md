# 구현 노트: 바탕화면·포커스·설정 분류·Wayland 입력기·OSK·미디어 키·키 리매핑

- 작성일: 2026-12-21
- 관련 요청:
  - `prompts/prompt-20261221-013800-wallpaper-focus-settings-ime.md`
  - `prompts/prompt-20261221-022400-pane-osk.md`
  - `prompts/prompt-20261221-030500-media-keys-and-key-remap.md`
- 구현 커밋: `qt` `78f9eea` → `master` 병합 `59a9647`

## 1. 사용자 결정 요약

1. **설정 저장 포맷**: 별도 INI가 아니라 기존 `settings-daemon` JSON(`~/.config/pane/display-settings.json`)에 통합 저장.
2. **Wayland 입력기 연결**: KDE Plasma Wayland(KWin)와 동일하게 `X-KDE-Wayland-VirtualKeyboard=true` `.desktop` 파일 탐색·실행 및 `zwp_text_input_v3` + `zwp_input_method_v2` + `zwp_virtual_keyboard_v1` 프로토콜로 연결.
3. **OSK 아키텍처**: Fcitx 5를 대체하는 입력기가 아니라, 컴포지터가 신뢰된 소켓(`socketpair` + `WAYLAND_SOCKET`)으로 실행하는 별도 Qt Quick 프로세스(`pane-osk`)가 표준 `zwp_virtual_keyboard_v1`로 키 이벤트를 주입해 Fcitx 5가 글자 조합을 수행.
4. **OSK 표시/예약 정책**: 기본 모드 `"auto"`, 표시 시 하단 영역 예약(`exclusiveZone = keyboardHeight`), 화면 가로 전체 폭 사용. Control Panel 타일 본체 클릭은 `enabled` ↔ `disabled` 토글만, 오른쪽 화살표(`>`)로 4가지 모드(`disabled` / `auto` / `enabled` / `pinned`) 세부 선택.
5. **미디어 키(볼륨/밝기)**: 1회 입력당 5% 단위 조절, 잠금 화면 활성 상태에서도 동작.
6. **키보드 키 리매핑**: 설정 앱 `Inputs` 페이지에서 물리 키 → 대상 키심(예: `Right Alt` → `Hangul`) 추가/삭제 및 즉시 반영.
7. **브랜치 합병**: `master`의 구 GTK 단독 커밋(`6ed02d0`) 내용은 폐기하고 `qt` 트리로 대체 병합 후 `origin/qt`·`origin/master` 푸시.

---

## 2. 기능별 구현 내역

### 2.1 설정 가능한 바탕화면 (Wallpaper)

- **저장 및 D-Bus (`settings-daemon`)**:
  - `SettingsStore`: `display-settings.json`의 `"shell"` 섹션에 `wallpaper_type` (`"color"` / `"image"`, 기본 `"color"`), `wallpaper_path` (로컬 이미지 경로), `wallpaper_color` (`"#rrggbb"`, 기본 `"#17122b"`), `wallpaper_fit` (`"cover"` / `"contain"` / `"stretch"` / `"center"` / `"tile"`, 기본 `"cover"`) 저장.
  - `ShellService` (`org.pane.Settings.Shell`): `Get/SetWallpaperType`, `Get/SetWallpaperPath`, `Get/SetWallpaperColor`, `Get/SetWallpaperFit` 메서드와 `WallpaperChanged()` 시그널 추가.
- **렌더링 (`shell`)**:
  - `LayerSurface::Role::Background`: `LayerShellQt::Window::LayerBackground`, `exclusiveZone = -1`, 4변 앵커(`AnchorTop | AnchorBottom | AnchorLeft | AnchorRight`), `KeyboardInteractivityNone`.
  - `DesktopScreens`: 연결된 모든 출력(모니터)을 추적해 `Main.qml`에서 출력마다 `DesktopBackground.qml` 창을 생성.
  - `ShellSettings`: 데몬의 wallpaper 속성을 구독해 실시간 반영.
- **설정 UI (`settings-application`)**:
  - `ShellSettingsClient` + `ShellDetail.qml`: `Wallpaper` 섹션에 미리보기, 유형 선택, 이미지 선택(`FileDialog`), 맞춤 방식(`cover`/`contain`/`stretch`/`center`/`tile`), 단색 선택(`ColorDialog`) 추가.

### 2.2 창 닫힘·최소화 시 자동 포커스 이동 제거

- **원인**: 기존 코드가 창 unmap/최소화/오버레이 닫힘 시 `Server::focusNext(view)`를 무조건 호출해 첫 번째 앱 창으로 포커스가 강제 이동하던 문제.
- **변경 (`compositor`)**:
  - `Server::clearFocus()` 추가: 잠금 화면이나 `exclusive` 키보드 레이어 표면이 활성 상태가 아니면 현재 포커스된 뷰의 active 상태만 해제하고 `wlr_seat_keyboard_notify_clear_focus(seat_)` 호출.
  - `XdgView::handleUnmap`, `XdgView::setMinimized(true)`, `XwaylandView::onUnmap`, `XwaylandView::setMinimized(true)`, `LayerSurface::handleUnmap`, `XwaylandUnmanaged::onUnmap`(부모 창 없을 때), `Server::restoreFocusAfterUnlock`(이전 표면 없을 때)에서 `focusNext` 대신 `clearFocus` 호출.
  - `Server::focusNext()` (창 전환 단축키 `Alt+F1`)에서 최소화(`minimized()`)된 창 제외.

### 2.3 설정 앱 사이드바 분류 추가

- `settings-application/ui/SettingsSidebar.qml`: `ListModel` + `ListView.section` + KDE Kirigami 6 `Kirigami.ListSectionHeader`를 사용해 기존 10개 항목을 별도 하위 메뉴 depth 없이 4개 텍스트 헤더로 그룹화:
  - **Input & Output**: Display Settings, Inputs, Sound, Brightness
  - **Network**: Network, Bluetooth
  - **Shell Behavior**: Shell, Shortcuts, Lock Screen
  - **Power**: Power

### 2.4 KDE Wayland 방식 입력기 연결 (Virtual Keyboard)

- **프로토콜 (`compositor`)**:
  - `wlroots-0.20` 내장 `wlr_text_input_manager_v3`, `wlr_input_method_manager_v2`, `wlr_virtual_keyboard_manager_v1` 사용 (`compositor/CMakeLists.txt`에서 `wlr_input_method_v2.h`의 C++ 예약어 `delete` 필드를 `delete_`로 치환).
  - `InputMethodRelay` (`InputMethodRelay.hpp/.cpp`):
    - `seat_->keyboard_state.events.focus_change` 구독 → `text_input_v3` `enter`/`leave` 및 `input_method_v2` `activate`/`deactivate` 중계.
    - `surrounding_text`, `text_change_cause`, `content_type`, `preedit_string`, `commit_string`, `delete_surrounding_text` 양방향 전달.
    - `grab_keyboard`: 활성 grab으로 키/모디파이어 전달.
  - `InputMethodPopup` (`InputMethodPopup.hpp/.cpp`): 입력기 후보창 팝업을 `overlayLayer_`에 배치하고 포커스 표면 원점 + `cursor_rectangle` 기준 출력 경계에 맞게 클램핑.
  - `InputMethodProcess` + `DesktopExec`: `glib-2.0` (`GKeyFile`, `g_shell_parse_argv`)으로 선택된 `.desktop`의 `Exec=`를 파싱(필드 코드 `%u`/`%f` 등 제거)해 컴포지터 자식으로 실행/교체/종료.
- **카탈로그 및 설정 (`settings-daemon`, `settings-application`)**:
  - `VirtualKeyboardCatalog` (`glib-2.0` `GKeyFile`): XDG `applications` 경로에서 `X-KDE-Wayland-VirtualKeyboard=true`인 `.desktop` 항목 탐색.
  - `display-settings.json` `"inputs.virtual_keyboard"` 저장, `org.pane.Settings.Inputs` / `org.pane.Compositor.Inputs` 연동 및 데몬 시작 시 자동 실행.
  - `InputsDetail.qml`에 `Virtual Keyboard` 선택 `ComboBox` 추가.

### 2.5 독립 Wayland OSK (`pane-osk`) 및 Control Panel 제어

```
pane-osk (Qt Quick + LayerShellQt)
  ├─ zwp_virtual_keyboard_v1 (socketpair + WAYLAND_SOCKET) ──▶ compositor Keyboard
  │     └─ isOwnVirtualKeyboard() == false ──▶ InputMethodRelay keyboard_grab ──▶ Fcitx 5
  │                                                └─ Fcitx 5 조합 결과 / 자체 virtual_keyboard (grab 우회) ──▶ 앱
  └─ D-Bus 구독: org.pane.Compositor.Inputs (OskVisibleChanged), org.pane.Settings.Shell (테마)
```

- **무한 루프 방지 (`InputMethodRelay::isOwnVirtualKeyboard`)**:
  - `wl_resource_get_client(vk->resource) == wl_resource_get_client(inputMethod_->resource)`로 판별해 현재 입력기(Fcitx 5 등) 자신이 생성한 가상 키보드만 `keyboard_grab`을 우회한다.
  - 별도 클라이언트인 `pane-osk`의 가상 키보드 이벤트는 `keyboard_grab`을 거쳐 Fcitx 5로 전달되므로 한글/CJK 조합이 정상 동작한다.
- **가시성 정책 (`OskPolicy`)**:
  - 4가지 모드: `disabled` (항상 숨김), `auto` (물리 키보드 없고 텍스트 입력 활성 시 표시, 기본값), `enabled` (텍스트 입력 활성 시 항상 표시), `pinned` (항상 표시).
  - `Server`가 물리 키보드 핫플러그(`addInputDevice`/`removeKeyboard`)와 `InputMethodRelay::textInputActive()` 변화를 합쳐 `OskVisibleChanged(b)` 발행.
- **신뢰 실행 (`OskProcess`)**:
  - `LockscreenProcess`와 동일한 패턴으로 `socketpair(AF_UNIX, SOCK_STREAM)` + `wl_client_create` + `WAYLAND_SOCKET=3`으로 `pane-osk` 실행 (`PANE_OSK_EXECUTABLE` 또는 형제 바이너리).
- **`osk/` (`pane-osk`)**:
  - `VirtualKeyboardClient`: `QWaylandClientExtension`으로 `zwp_virtual_keyboard_manager_v1` 바인딩, `xkbcommon`으로 `us` keymap을 생성해 `memfd_create`로 전달. 모디파이어 활성 시 모디파이어 키코드(`KEY_LEFTSHIFT` 등)와 `zwp_virtual_keyboard_v1_modifiers`를 함께 전송.
  - `OskController`: `LayerShellQt::Window` (`LayerOverlay`, `AnchorBottom | AnchorLeft | AnchorRight`, `exclusiveZone = keyboardHeight`, `KeyboardInteractivityNone`) 및 `Theme` 동기화.
  - `OskWindow.qml` / `KeyButton.qml`: 화면 가로 폭 전체 5행 QWERTY + `Ctrl`/`Meta`/`Alt`/`Shift`/`Enter`/`Backspace`/`Space`/`한/영`(`KEY_HANGEUL`)/방향키/`Fn`(`Esc`, `F1`~`F12`).
  - 2026-12-29: 키를 짧게 터치하면 손을 뗄 때 한 번 입력한다. 길게 터치하면 오른쪽 클릭으로 처리해 문자를 입력하거나 수정 키 상태를 바꾸지 않는다. 마우스 왼쪽 버튼은 누르는 즉시 입력하며, `Backspace`와 방향키는 누르고 있으면 반복 입력한다.
- **Control Panel (`shell`)**:
  - `OskControl` + `ControlPanel.qml` (`ConnectivityTile`, `assets/icons/keyboard.svg`) + `OskPage.qml`: 타일 본체 클릭 시 `enabled` ↔ `disabled` 토글, 오른쪽 화살표 클릭 시 4가지 모드 및 물리 키보드 연결 상태 표시 페이지로 이동.

### 2.6 볼륨 / 밝기 미디어 키 지원

- **컴포지터 (`compositor`)**:
  - `ShortcutActions.cpp`: `audio.volume_up` (`XF86AudioRaiseVolume`), `audio.volume_down` (`XF86AudioLowerVolume`), `audio.mute` (`XF86AudioMute`), `brightness.up` (`XF86MonBrightnessUp`), `brightness.down` (`XF86MonBrightnessDown`) 추가 (단축키 설정에서 커스텀 가능).
  - `Keyboard::handlePress`: 잠금 화면(`sessionLocked()`) 상태에서도 모디파이어 없는 5개 미디어 키 입력을 처리.
  - `InputDbus` (`org.pane.Compositor.Inputs`): 컴포지터 메인 루프를 블로킹하지 않도록 `MediaKey(s action)` D-Bus 시그널만 발행.
- **설정 데몬 (`settings-daemon`)**:
  - `InputClient`: `MediaKey(s)` 구독 → `Daemon`이 ±5% (`0.05`) 단위로 처리.
  - `AudioService::stepDefaultVolume` / `toggleDefaultMute`: 기본 출력 장치 볼륨 0.0~1.0 클램프(0% 도달 시 음소거, >0% 시 음소거 해제).
  - `BrightnessService::stepBrightness`: 내장 화면 우선(없으면 첫 제어 가능 출력), 최소 1% (`0.01`)~100% 클램프, 저장 및 `BrightnessChanged` 발행.

### 2.7 물리 키보드 키 리매핑

- **컴포지터 (`compositor`)**:
  - `KeymapBuilder` (`KeymapBuilder.hpp/.cpp`): 허용된 XKB 키코드명(`RALT`, `RCTL`, `CAPS`, `LALT`, `LCTL`, `LWIN`, `RWIN`, `MENU`, `ESC`, `TAB`, `INS`, `DELE`, `TLDE`, `BKSL` 등)과 `xkb_keysym_from_name`으로 대상 키심 유효성을 검증한 뒤, `xkb_keymap_new_from_string(..., XKB_KEYMAP_FORMAT_TEXT_V1, ...)`로 keymap 컴파일.
  - 각 매핑마다 `replace key <FROM> { ... };` + `modifier_map None { <FROM> };` (+ 대상이 모디파이어일 때 해당 `modifier_map`)을 생성하므로 `RALT → Hangul` 시 `Mod1` 모디파이어가 깨끗하게 제거됨.
  - `Server::setKeyRemaps`: 모든 물리 키보드(`!isVirtual()`)에 `wlr_keyboard_set_keymap`을 즉시 적용하고 `InputMethodRelay::refreshGrabKeyboard()`로 활성 IME grab keymap도 재동기화. 가상 키보드(`pane-osk`, Fcitx 5)는 자체 keymap 유지.
  - `InputDbus`: `GetKeyRemaps() → a{sv}`, `SetKeyRemaps(a{sv}) → b`, `KeyRemapsChanged()`.
- **설정 데몬 & 설정 앱 (`settings-daemon`, `settings-application`)**:
  - `SettingsStore`: `display-settings.json` `"inputs.key_remaps"` (`{"RALT": "Hangul", ...}`) 저장/복원.
  - `InputService` (`org.pane.Settings.Inputs`): 유효성 검증 및 컴포지터 적용 성공 시 JSON 저장. 데몬 시작 시 `Daemon::applyStoredInputs()`로 자동 복원.
  - `InputSettingsClient` + `InputsDetail.qml`: `Key Remapping` 섹션(원본 키 / 대상 키 `ComboBox` + `Add` 버튼 + 활성 매핑 목록 및 행별 삭제 버튼).

---

## 3. 검증 및 배포 결과

- **빌드 및 린트**:
  - Debug (`build/`) 및 Release (`build-release/`, `-DBUILD_TESTING=OFF`) 전체 7개 실행 파일(`pane-compositor`, `pane-shell`, `pane-osk`, `pane-settings-daemon`, `pane-settings`, `pane-lockscreen`, `pane-polkit-agent`) 경고/오류 없이 빌드 완료.
  - `pane-osk_qmllint`, `pane-shell_qmllint`, `pane-settings_qmllint` 통과.
- **자동 테스트 (`ctest --test-dir build -E pane-screenshot-path --output-on-failure`)**:
  - 45/45 전체 통과 (`pane-desktop-exec`, `pane-osk-policy`, `pane-keymap-builder`, `pane-virtual-keyboard-catalog`, `pane-settings-store`, `pane-shell-service`, `pane-settings-shell-client`, `pane-shell-ui`, `pane-settings-navigation` 포함).
  - (`pane-screenshot-path`는 샌드박스 내 `mkdtemp` 제한으로 제외; 본 변경과 무관.)
- **태블릿 배포**:
  - 미니 PC Release 빌드 7개 바이너리를 `idev@100.112.231.108:/home/idev/Projects/PaneCompositor/build/`로 동기화, 원격 `sha256sum` 일치 및 `ldd` 누락 라이브러리 없음 확인.

## 4. 실기기에서 추가 확인할 사항

- 실제 태블릿 Wayland 세션에서 Fcitx 5(`org.fcitx.Fcitx5.desktop`) 선택 후 `pane-osk` 터치 입력 및 물리 키보드 `RALT → Hangul` 전환으로 한글 조합·후보창 팝업 위치 확인.
- 하드웨어 볼륨/밝기 키 입력(잠금 해제 상태 및 잠금 화면 상태) 시 실제 오디오 싱크·백라이트 변화 확인.
- 바탕화면 이미지(`cover`/`contain`/`stretch`/`center`/`tile`) 및 다중 모니터 연결 시 배경 출력 확인.
