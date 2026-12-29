# D-Bus 관계 일람

PaneCompositor의 모든 프로세스 간 통신은 세션 버스 위 D-Bus로만 이뤄진다.
누가 무엇을 소유하고, 누가 무엇을 구독/호출하는지 한눈에 정리한다.

상태: 전부 구현됨. 상세 스펙은 각 인터페이스 표를 따른다.

## 서비스·오브젝트 목록

| 제공자 | 서비스 | 오브젝트 경로 | 인터페이스 |
|---|---|---|---|
| 컴포지터 | `org.pane.Compositor` | `/org/pane/Compositor/Display` | `org.pane.Compositor.Display` |
| 컴포지터 | `org.pane.Compositor.Inputs` | `/org/pane/Compositor/Inputs` | `org.pane.Compositor.Inputs` |
| 컴포지터 | `org.pane.Compositor` | `/org/pane/Compositor/Windows` | `org.pane.Compositor.Windows` |
| 컴포지터 | `org.pane.Compositor` | `/org/pane/Compositor/Shell` | `org.pane.Compositor.Shell` |
| 컴포지터 | `org.pane.Compositor` | `/org/pane/Compositor/Screenshot` | `org.pane.Compositor.Screenshot` |
| 컴포지터 | `org.pane.Compositor.Power` | `/org/pane/Compositor/Power` | `org.pane.Compositor.Power` |
| 컴포지터 | `org.pane.Compositor` | `/org/pane/Compositor/Session` | `org.pane.Compositor.Session` |
| 컴포지터 | `org.pane.Compositor` | `/org/pane/Compositor/Shortcuts` | `org.pane.Compositor.Shortcuts` |
| 컴포지터 | `org.pane.Compositor` | `/org/pane/Compositor/RemoteInput` | `org.pane.Compositor.RemoteInput` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Display` | `org.pane.Settings.Display` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Inputs` | `org.pane.Settings.Inputs` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Shell` | `org.pane.Settings.Shell` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Network` | `org.pane.Settings.Network` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Bluetooth` | `org.pane.Settings.Bluetooth` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Brightness` | `org.pane.Settings.Brightness` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Audio` | `org.pane.Settings.Audio` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Power` | `org.pane.Settings.Power` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Lock` | `org.pane.Settings.Lock` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Shortcuts` | `org.pane.Settings.Shortcuts` |
| 포털 (`pane-portal`) | `org.freedesktop.impl.portal.desktop.pane` | `/org/freedesktop/portal/desktop` | `org.freedesktop.impl.portal.{Settings,Screenshot,ScreenCast,RemoteDesktop}` |
| 포털 (`pane-portal`) | `org.pane.Portal` | `/org/pane/Portal/Sessions` | `org.pane.Portal.Sessions` |

## 컴포지터 제공 API

### Display (`org.pane.Compositor.Display`)

출력 조회·적용의 실행 엔드포인트. 메서드·시그널 목록은
[화면 설정 API 일람](DisplaySettings.md)과 동일하다.

| 소비자 | 용도 |
|---|---|
| 데몬 `CompositorClient` | 저장값 적용(`ApplyOutput` 등), 핫플러그 감지(`OutputsChanged`/`OutputChanged`/`TouchDevicesChanged` 구독), X11 앱 키우기 설정 적용(`SetXwaylandScaleApps`) |
| 셸 `BarScreens` | 바 배치용 출력 정보(`GetOutputs`/`GetOutput`/`GetPrimary`) + 회전·구성 변경 감지(시그널 구독) |

### Inputs (`org.pane.Compositor.Inputs`)

| 메서드/시그널 | 방향 |
|---|---|
| `GetTapToClick() → b` | 조회 |
| `SetTapToClick(b) → b` | 적용 |
| `GetVirtualKeyboard() → s` | 현재 실행 중인 Virtual Keyboard `.desktop` 경로 조회 (`""` = 없음) |
| `SetVirtualKeyboard(s) → b` | `X-KDE-Wayland-VirtualKeyboard=true` `.desktop` 실행/전환/중지 |
| `GetOskMode() → s` / `SetOskMode(s) → b` | OSK 모드 조회/적용 (`"disabled"` / `"auto"` / `"enabled"` / `"pinned"`) |
| `GetOskVisible() → b` | 현재 OSK 표시 여부 (`pane-osk`가 구독) |
| `GetHasPhysicalKeyboard() → b` | 물리 키보드 연결 여부 |
| `GetKeyRemaps() → a{sv}` / `SetKeyRemaps(a{sv}) → b` | 물리 키보드 XKB 키 리매핑 맵 조회/적용 (예: `"RALT": "Hangul"`) |
| `TapToClickChanged()` | 변경 알림 |
| `GetTouchpadNaturalScroll() → b`, `SetTouchpadNaturalScroll(b) → b` | 터치패드 스크롤 반전 |
| `GetMouseNaturalScroll() → b`, `SetMouseNaturalScroll(b) → b` | 마우스 스크롤 반전 |
| `TouchpadNaturalScrollChanged()`, `MouseNaturalScrollChanged()` | 변경 알림 |
| `VirtualKeyboardChanged()` | 변경 알림 |
| `OskModeChanged()` / `OskVisibleChanged(b)` / `HasPhysicalKeyboardChanged(b)` | OSK 상태 변경 알림 |
| `KeyRemapsChanged()` | 키 리매핑 변경 알림 |
| `MediaKey(s)` | 미디어 키 입력 알림 (`"volume_up"`, `"volume_down"`, `"volume_mute"`, `"brightness_up"`, `"brightness_down"`) |

| 소비자 | 용도 |
|---|---|
| 데몬 `InputClient` | 저장값 적용, 변경 전파, `MediaKey` 수신 시 볼륨/밝기 5% 단계 조절 |

### Power (`org.pane.Compositor.Power`)

[전원 버튼과 덮개 동작](design/Power.md). 동작 값: `system` / `screen_off` / `ignore`.

| 메서드/시그널 | 방향 |
|---|---|
| `GetPowerButtonAction() → s` / `SetPowerButtonAction(s) → b` | 조회/적용 (`system`, `screen_off`) |
| `GetLidCloseAction() → s` / `SetLidCloseAction(s) → b` | 조회/적용 (`system`, `screen_off`, `ignore`) |
| `GetScreenOff() → b` / `SetScreenOff(b) → b` | 전원 버튼식 화면 꺼짐 조회/모든 화면 끄기·켜기 (`false`: logind 잠금을 못 잡아 끄지 않음) |
| `GetScreenOffTimeout() → u` / `SetScreenOffTimeout(u) → b` | 화면 자동끄기: 입력 없이 지난 초, 0 = 안 함 |
| `GetAutoSuspendTimeout() → u` / `SetAutoSuspendTimeout(u) → b` | 자동 절전: 모든 화면이 꺼진 뒤 입력 없이 지난 초, 0 = 안 함 (실제 seat 세션에서 `logind.Suspend(false)` 비동기 호출) |
| `ScreenOffChanged(b)` | 전원 버튼, 자동끄기나 `SetScreenOff`로 모든 화면이 꺼지거나 켜짐 (덮개로 내장 화면만 꺼진 것은 제외) |

`Set*Action`은 지원하지 않는 값이면 `InvalidArgs` 오류, 값은 받았지만 logind 잠금을 못 잡았으면 `false`
(그동안 그 이벤트는 logind가 처리)를 돌려준다.

| 소비자 | 용도 |
|---|---|
| 데몬 `PowerClient` | 저장값 적용 |

### Windows (`org.pane.Compositor.Windows`)

| 메서드/시그널 | 방향 |
|---|---|
| `ListWindows() → aa{sv}` | 스택 순서(최상단 우선) 창 목록 (`id`, `identifier`, `app_id`, `title`, `pid`, `x`, `y`, `width`, `height`, `output`, `active`, `minimized`, `maximized`, `fullscreen`) |
| `ListCaptureWindows() → aa{sv}` | 일반 창과 열린 Apps 메뉴의 캡처 정보. Apps 메뉴에는 일반 창의 숫자 ID가 없으며 닫으면 `identifier`가 만료된다. 잠금 중에는 거부한다. |
| `ActivateWindow(t id) → b` | 창 최소화 해제 및 포커스/최상단 올리기 |
| `MoveResizeWindow(t id, i x, i y, i width, i height) → b` | 창 논리 좌표 이동 및 크기 요청 |
| `CloseWindow(t id) → b` | 창 닫기 요청 |
| `CenterWindow(app_id, title) → b` | 창 중앙 이동 요청 |
| `WindowsChanged()` | 창 생성·소멸·위치·크기·제목/앱ID/활성 변경 알림 |

### Computer Use 창 조회

Pane 세션에서만 검색 경로에 추가하는 `pane-compat/umbriel`은 Python 3과 systemd의 `busctl`을 사용한다. `windows --json`은 `ListCaptureWindows`의 Wayland 식별자를 반환하고 `outputs --json`은 `GetOutput`의 `logical_width`, `logical_height`, 위치와 배율을 전달한다. `msg window-focus ID`는 최신 목록에서 식별자를 확인한 뒤 일반 창에 `ActivateWindow`를 호출한다. Apps 메뉴는 이미 키보드 포커스를 가지고 있을 때만 성공한다.

`grim -T ID`로 각 대상을 직접 캡처할 수 있다. Computer Use가 화면을 캡처해 자르는 경우에는 클라이언트가 논리 좌표를 캡처 픽셀로 변환한다. 전체 Umbriel 명령이나 소켓은 제공하지 않는다.

### RemoteInput (`org.pane.Compositor.RemoteInput`)

`pane-portal`의 `RemoteDesktop` 백엔드가 컴포지터의 `libeis` Emulated Input Server 세션을 열고 제어하기 위한 인터페이스.
세션을 열 때 Pane 포털의 D-Bus 이름 소유자를 확인하고, 입력과 종료 요청도 해당 연결에서만 받는다.

| 메서드/시그널 | 방향 |
|---|---|
| `OpenEisSession(u devices) → (sh)` | `devices` (`1`=Keyboard, `2`=Pointer, `4`=Touch)용 `libeis` 세션 ID 및 클라이언트 소켓 FD 반환 |
| `CloseEisSession(s session_id) → b` | 세션 종료 및 눌린 키·버튼·터치 자동 해제 |
| `NotifyPointerMotion`, `NotifyPointerMotionAbsolute`, `NotifyPointerButton`, `NotifyPointerAxis`, `NotifyPointerAxisDiscrete`, `NotifyKeyboardKeycode`, `NotifyKeyboardKeysym`, `NotifyTouchDown`, `NotifyTouchMotion`, `NotifyTouchUp` | 구형 `RemoteDesktop` D-Bus 직접 입력 호환 중계 |
| `SessionClosed(s session_id)` | EIS 클라이언트 연결 종료 알림 |

| 소비자 | 용도 |
|---|---|
| 셸 `CompositorWindows` | 작업표시줄·창 목록의 "중앙으로 보내기" |

### Shell (`org.pane.Compositor.Shell`)

| 시그널 | 발생 조건 |
|---|---|
| `ToggleLauncher()` | Super 키 입력 (`Keyboard` → `Server::toggleLauncher`) |

| 메서드 | 값 |
|---|---|
| `SetMainColor(s) → b` | `"purple"` / `"blue"`. 창 최대화 미리보기 색을 바꾼다. 모르는 이름이면 `false` |
| `SetColorScheme(s) → b` | `"dark"` / `"light"`. 미리보기 안쪽의 옅은 색을 그 구성에 맞춘다(테두리는 구성과 무관하게 메인 색의 중간 톤). 모르는 이름이면 `false` |

| 소비자 | 용도 |
|---|---|
| 셸 `CompositorEvents` | 구독 후 `Main.toggleLauncher()` 호출 |
| 데몬 `CompositorShellClient` | 데몬이 시작해 컴포지터를 찾았을 때, 색 구성·메인 색이 바뀔 때, 컴포지터가 `org.pane.Compositor` 이름을 다시 얻었을 때 `SetColorScheme`·`SetMainColor`로 전달. 응답을 기다리지 않는다(실패는 로그만) |

### Screenshot (`org.pane.Compositor.Screenshot`)

| 메서드 | 방향 |
|---|---|
| `TakeFullScreen() → s` | 전체화면 캡처. 저장한 PNG 파일 경로를 돌려준다 |

- 모든 출력을 화면 배치 그대로 한 장의 PNG로 저장한다. 실제 캡처는 grim(1)이
  wlr-screencopy 프로토콜로 한다. 컴포지터는 grim이 끝난 뒤에 응답한다.
  grim이 15초 안에 끝나지 않으면 강제로 끝내고 실패로 응답한다.
- wlr-screencopy는 컴포지터가 직접 띄운 grim만 쓸 수 있다. 다른 Wayland
  클라이언트에는 그 전역 객체가 보이지 않는다.
- 저장 위치: `<사진 폴더>/Screenshots/Screenshot_<yyyy><MM><dd>_<hh><mm><ss>.png`
  (KDE Spectacle 기본값). 사진 폴더는 `user-dirs.dirs`의 `XDG_PICTURES_DIR`,
  없으면 `~/Pictures`. 같은 이름이 있으면 `_1`, `_2`…를 붙인다.
- 오류: 캡처 중에 또 부르면 `org.pane.Compositor.Screenshot.Busy`, 저장 실패(grim
  미설치 포함)는 `org.pane.Compositor.Screenshot.Failed`.

| 소비자 | 용도 |
|---|---|
| 단축키 | Print Screen 또는 사용자 지정 키. 잠금 중에는 D-Bus 요청도 거부한다. |

### Session (`org.pane.Compositor.Session`)

세션 잠금 ([잠금화면 설계](design/LockScreen.md)).

| 메서드/시그널 | 방향 | 값 |
|---|---|---|
| `Logout()` | 로그아웃 | 잠금 해제 상태에서 Pane 셸만 요청 가능. 컴포지터의 이벤트 루프를 종료하고 세션을 정리한다. |
| `Lock() → b` | 지금 잠금 | 호출 뒤 잠겨 있으면 true (이미 잠겨 있어도 true) |
| `GetLocked() → b` | 조회 | 잠겨 있으면 true |
| `GetLockAfterScreenOff() → bu` | 조회 | 화면 끌 때 잠금 켬/끔, 꺼진 뒤 초(0 = 즉시) |
| `SetIdlePolicy(bub) → b` | 적용 | 자동 잠금 여부, 지연 시간(초), 자동 화면 꺼짐·잠금·절전 일시정지를 함께 적용한다. |
| `SetLockAfterScreenOff(bu) → b` | 적용 | 같은 값. 화면이 이미 꺼져 있으면 꺼진 시각부터 다시 잰다 |
| `LockedChanged(b)` | 변경 알림 | 잠김/풀림 |

| 소비자 | 용도 |
|---|---|
| 데몬 `SessionClient` | 저장한 "화면 끌 때 잠금" 값 적용 |

## 데몬 제공 API (정책 저장소)

데몬은 모든 설정의 단일 소유자다. 파일(`~/.config/pane/display-settings.json`)에
저장하고, 컴포지터에는 적용만 위임한다.

### Settings.Display — [화면 설정 API 일람](DisplaySettings.md) 참조

- `GetOutput(s)`에는 EDID 물리 크기(`phys_width`, `phys_height`)와 계산된 `dpi`, `recommended_scale`이 포함된다.
- `GetAutoHiDpi() → b` / `SetAutoHiDpi(b) → b` / `AutoHiDpiChanged()`: 수동 배율이 저장되지 않은 모니터에 EDID 권장 배율을 자동 적용할지 설정한다(기본 `true`).

| 소비자 | 용도 |
|---|---|
| 설정 앱 `displayClient` | Display 설정 UI 읽기/쓰기 |

### Settings.Inputs (`org.pane.Settings.Inputs`)

| 메서드/시그널 | 방향 |
|---|---|
| `GetTapToClick() → b` | 조회 |
| `SetTapToClick(b) → b` | 저장 후 컴포지터에 적용 |
| `GetVirtualKeyboard() → s` | 현재 선택된 Virtual Keyboard `.desktop` 경로 조회 |
| `SetVirtualKeyboard(s) → b` | 저장 후 컴포지터에 적용 (`""` = 사용 안 함) |
| `ListVirtualKeyboards() → aa{sv}` | 설치된 `X-KDE-Wayland-VirtualKeyboard=true` 목록 (`id`, `name`) |
| `GetOskMode() → s` / `SetOskMode(s) → b` | OSK 모드 조회/저장 후 컴포지터에 적용 (기본 `"auto"`) |
| `GetHasPhysicalKeyboard() → b` | 물리 키보드 연결 여부 조회 |
| `GetKeyRemaps() → a{sv}` / `SetKeyRemaps(a{sv}) → b` | 물리 키보드 키 리매핑 조회/저장 후 컴포지터에 적용 (`inputs.key_remaps`) |
| `TapToClickChanged()` | 변경 알림 |
| `GetTouchpadNaturalScroll() → b`, `SetTouchpadNaturalScroll(b) → b` | 터치패드 스크롤 반전 |
| `GetMouseNaturalScroll() → b`, `SetMouseNaturalScroll(b) → b` | 마우스 스크롤 반전 |
| `TouchpadNaturalScrollChanged()`, `MouseNaturalScrollChanged()` | 변경 알림 |
| `VirtualKeyboardChanged()` | 변경 알림 |
| `OskModeChanged()` / `HasPhysicalKeyboardChanged(b)` | OSK 상태 변경 알림 |
| `KeyRemapsChanged()` | 키 리매핑 변경 알림 |

| 소비자 | 용도 |
|---|---|
| 설정 앱 `inputClient` | Inputs 설정 UI 읽기/쓰기 |

### Settings.Shell (`org.pane.Settings.Shell`)

| 메서드/시그널 | 방향 | 값 |
|---|---|---|
| `GetBarPosition() → s` / `SetBarPosition(s) → b` | 조회/저장 | `"top"` / `"bottom"` |
| `GetBarMonitors() → s` / `SetBarMonitors(s) → b` | 조회/저장 | `"primary"` / `"all"` |
| `GetColorScheme() → s` / `SetColorScheme(s) → b` | 조회/저장 | `"dark"` / `"light"` (기본 `"dark"`) |
| `GetMainColor() → s` / `SetMainColor(s) → b` | 조회/저장 | `"purple"` / `"blue"` (기본 `"purple"`) |
| `GetWallpaperType() → s` / `SetWallpaperType(s) → b` | 조회/저장 | `"color"` / `"image"` (기본 `"color"`) |
| `GetWallpaperPath() → s` / `SetWallpaperPath(s) → b` | 조회/저장 | 로컬 이미지 파일 경로 (기본 `""`) |
| `GetWallpaperColor() → s` / `SetWallpaperColor(s) → b` | 조회/저장 | `"#rrggbb"` 배경 단색 (기본 `"#17122b"`) |
| `GetWallpaperFit() → s` / `SetWallpaperFit(s) → b` | 조회/저장 | `"cover"` / `"contain"` / `"stretch"` / `"center"` / `"tile"` (기본 `"cover"`) |
| `BarPositionChanged()` / `BarMonitorsChanged()` / `ColorSchemeChanged()` / `MainColorChanged()` / `WallpaperChanged()` | 변경 알림 | |

| 소비자 | 용도 |
|---|---|
| 설정 앱 `shellClient` | Shell 설정 UI 읽기/쓰기 |
| 셸 `ShellSettings` | 읽기 전용 구독, 바 위치·모니터 모드·색 구성(다크/라이트, 메인 색) 실시간 반영 |
| 인증 창 `ColorSchemeClient` | 읽기 전용 구독(`GetColorScheme`/`GetMainColor`, `ColorSchemeChanged`/`MainColorChanged`). polkit 등록 뒤 비동기로 읽고, 데몬이 없으면 다크·보라 |

### Settings.Power (`org.pane.Settings.Power`)

| 메서드/시그널 | 방향 |
|---|---|
| `GetPowerButtonAction() → s` / `SetPowerButtonAction(s) → b` | 조회/저장 후 컴포지터에 적용 (`true` = 저장됨, 적용 실패는 로그만, 지원 안 하는 값은 `false`) |
| `GetLidCloseAction() → s` / `SetLidCloseAction(s) → b` | 조회/저장 후 컴포지터에 적용 (`true` = 저장됨, 적용 실패는 로그만) |
| `GetScreenOffTimeout() → u` / `SetScreenOffTimeout(u) → b` | 화면 자동끄기 초(0 = 안 함, 최대 86400) 조회/저장 후 적용 (범위 밖이면 `false`) |
| `GetAutoSuspendTimeout() → u` / `SetAutoSuspendTimeout(u) → b` | 화면 꺼진 뒤 자동 절전 초(0 = 안 함, 최대 86400) 조회/저장 후 적용 |
| `GetShowBatteryPercentage() → b` / `SetShowBatteryPercentage(b) → b` | 상단바 배터리 퍼센트 표시 여부 조회/저장 (기본 `true`) |
| `PowerButtonActionChanged()` / `LidCloseActionChanged()` / `ScreenOffTimeoutChanged()` / `AutoSuspendTimeoutChanged()` / `ShowBatteryPercentageChanged()` | 변경 알림 |

| 소비자 | 용도 |
|---|---|
| 설정 앱 `powerClient` | Power 설정 UI 읽기/쓰기 |
| 셸 `BatteryControl` | 상단바 배터리 퍼센트 표시 옵션 구독 |

### Portal (`pane-portal`, `org.freedesktop.impl.portal.desktop.pane` / `org.pane.Portal`)

서비스 `org.freedesktop.impl.portal.desktop.pane`, 경로 `/org/freedesktop/portal/desktop`.
`xdg-desktop-portal`이 `pane-portals.conf` (`default=pane;kde;gtk`)를 통해 호출한다.

- `org.freedesktop.impl.portal.Settings` (v1): `ReadAll`, `Read`, `SettingChanged` (`org.freedesktop.appearance`의 `color-scheme`, `accent-color` — `org.pane.Settings.Shell` 구독)
- `org.freedesktop.impl.portal.Screenshot` (v3): `Screenshot` (비대화형 전체/활성 창, 대화형 모니터/창 선택), `PickColor`
- `org.freedesktop.impl.portal.ScreenCast` (v5): `CreateSession`, `SelectSources`, `Start` (`ext-image-copy-capture-v1` → `libpipewire-0.3` 스트림, 모니터·개별 창 캡처, `restore_data`/`restore_token` 지원)
- `org.freedesktop.impl.portal.RemoteDesktop` (v2): `CreateSession`, `SelectDevices`, `Start` (단일 세션에서 `ScreenCast` 결합 지원), `ConnectToEIS` (`libeis` FD), 구형 `Notify*` 호환

세션 상태 제어 (`org.pane.Portal`, `/org/pane/Portal/Sessions`, `org.pane.Portal.Sessions`):
- `ListActiveSessions() → aa{sv}` / `StopSession(s id) → b` / `StopAllSessions() → b` / `ListRestoreTokens() → aa{sv}` / `RevokeRestoreToken(s token) → b` / `ActiveSessionsChanged()` (`pane-shell` `TopBar` 구독)
### Settings.Lock (`org.pane.Settings.Lock`)

저장 위치는 `display-settings.json`의 `"lock": {"lock_after_screen_off": true, "lock_delay": 0}`.
PIN은 해시만 `~/.config/pane/lockscreen-pin`(0600)에 둔다.

| 메서드/시그널 | 방향 | 값 |
|---|---|---|
| `GetLockAfterScreenOff() → b` / `SetLockAfterScreenOff(b) → b` | 조회/저장 후 컴포지터에 적용 | 기본 true |
| `GetLockDelay() → u` / `SetLockDelay(u) → b` | 조회/저장 후 컴포지터에 적용 | 초, 0~3600, 기본 0 |
| `GetPinSet() → b` | 조회 | PIN이 설정돼 있으면 true |
| `SetPin(s password, s pin) → s` | 계정 비밀번호(PAM) 확인 후 PIN 저장 | 성공 `""`, 실패 시 사용자에게 보일 메시지 |
| `RemovePin(s password) → s` | 계정 비밀번호 확인 후 PIN 삭제 | 성공 `""`, 실패 시 메시지 |
| `LockAfterScreenOffChanged()` / `LockDelayChanged()` / `PinSetChanged()` | 변경 알림 | |

PIN은 숫자만, 4자리 이상(32자리까지; 32는 구현상의 상한). `SetPin`, `RemovePin`은 비밀번호 확인이 끝난 뒤 답한다.

| 소비자 | 용도 |
|---|---|
| 설정 앱 `lockClient` | Lock Screen 페이지 읽기/쓰기 |

### Settings.Network / Bluetooth / Brightness / Audio — [빠른 제어 API](controls/QuickControlsDbus.md) 참조

| 소비자 | 용도 |
|---|---|
| 셸 `NetworkControl`, `BluetoothControl`, `BrightnessControl`, `AudioControl` | 제어 패널 읽기/쓰기 |
| 셸 `RotationControl` | 기존 `Settings.Display`의 `internal`·`auto_rotate`로 내장 화면 자동회전 켜기/끄기 |

데몬 쪽 외부 의존: NetworkManager·BlueZ·logind·iio-sensor-proxy(시스템 버스),
ddcutil-service(세션 버스), 사운드 서버(libpulse).

## 데이터 흐름

```
설정 앱 --(쓰기)--> 데몬 --(저장)--> JSON --(적용)--> 컴포지터 --(렌더)--> wlroots
설정 앱 <--(읽기/시그널)-- 데몬
셸 --(읽기/시그널)--> 데몬(Shell 섹션), 컴포지터(Display 섹션)
셸 --(CenterWindow)--> 컴포지터
셸 제어 패널 --(읽기/쓰기/시그널)--> 데몬(Network/Bluetooth/Brightness/Audio/Display)
컴포지터 --(ToggleLauncher 시그널)--> 셸
데몬 --(SetColorScheme/SetMainColor)--> 컴포지터(Shell 섹션)
인증 창 --(읽기/시그널)--> 데몬(Shell 섹션의 색 구성)
```

## 생명주기 규칙

- 컴포지터가 데몬을 먼저 띄우고, 데몬 버스 이름(`org.pane.Settings`) 소유를
  확인한 뒤 셸을 띄운다. 소유 확인 실패는 즉시 종료한다.
- 데몬 시작 실패와 bus 이름 미소유는 모두 fatal이다. 명시적 opt-out
  (`PANE_NO_SETTINGS_DAEMON=1`)만 예외다.
- 셸은 데몬 값 없이 바를 띄우지 않는다. 데몬 부재는 조용히 기본값으로
  동작하지 않고, 설정 도착 전까지 바가 없다.
