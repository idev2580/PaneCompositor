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
| 컴포지터 | `org.pane.Compositor` | `/org/pane/Compositor/Session` | `org.pane.Compositor.Session` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Display` | `org.pane.Settings.Display` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Inputs` | `org.pane.Settings.Inputs` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Shell` | `org.pane.Settings.Shell` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Network` | `org.pane.Settings.Network` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Bluetooth` | `org.pane.Settings.Bluetooth` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Brightness` | `org.pane.Settings.Brightness` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Audio` | `org.pane.Settings.Audio` |
| 데몬 | `org.pane.Settings` | `/org/pane/Settings/Lock` | `org.pane.Settings.Lock` |

## 컴포지터 제공 API

### Display (`org.pane.Compositor.Display`)

출력 조회·적용의 실행 엔드포인트. 메서드·시그널 목록은
[화면 설정 API 일람](DisplaySettings.md)과 동일하다.

| 소비자 | 용도 |
|---|---|
| 데몬 `CompositorClient` | 저장값 적용(`ApplyOutput` 등), 핫플러그 감지(`OutputsChanged`/`OutputChanged`/`TouchDevicesChanged` 구독) |
| 셸 `BarScreens` | 바 배치용 출력 정보(`GetOutputs`/`GetOutput`/`GetPrimary`) + 회전·구성 변경 감지(시그널 구독) |

### Inputs (`org.pane.Compositor.Inputs`)

| 메서드/시그널 | 방향 |
|---|---|
| `GetTapToClick() → b` | 조회 |
| `SetTapToClick(b) → b` | 적용 |
| `TapToClickChanged()` | 변경 알림 |

| 소비자 | 용도 |
|---|---|
| 데몬 `InputClient` | 저장값 적용, 변경 전파 |

### Windows (`org.pane.Compositor.Windows`)

| 메서드 | 방향 |
|---|---|
| `CenterWindow(app_id, title) → b` | 창 중앙 이동 요청 |

| 소비자 | 용도 |
|---|---|
| 셸 `CompositorWindows` | 작업표시줄·창 목록의 "중앙으로 보내기" |

### Shell (`org.pane.Compositor.Shell`)

| 시그널 | 발생 조건 |
|---|---|
| `ToggleLauncher()` | Super 키 입력 (`Keyboard` → `Server::toggleLauncher`) |

| 소비자 | 용도 |
|---|---|
| 셸 `CompositorEvents` | 구독 후 `Main.toggleLauncher()` 호출 |

### Session (`org.pane.Compositor.Session`)

세션 잠금 ([잠금화면 설계](design/LockScreen.md)).

| 메서드/시그널 | 방향 | 값 |
|---|---|---|
| `Lock() → b` | 지금 잠금 | 호출 뒤 잠겨 있으면 true (이미 잠겨 있어도 true) |
| `GetLocked() → b` | 조회 | 잠겨 있으면 true |
| `GetLockAfterScreenOff() → bu` | 조회 | 화면 끌 때 잠금 켬/끔, 꺼진 뒤 초(0 = 즉시) |
| `SetLockAfterScreenOff(bu) → b` | 적용 | 같은 값. 화면이 이미 꺼져 있으면 꺼진 시각부터 다시 잰다 |
| `LockedChanged(b)` | 변경 알림 | 잠김/풀림 |

| 소비자 | 용도 |
|---|---|
| 데몬 `SessionClient` | 저장한 "화면 끌 때 잠금" 값 적용 |

## 데몬 제공 API (정책 저장소)

데몬은 모든 설정의 단일 소유자다. 파일(`~/.config/pane/display-settings.json`)에
저장하고, 컴포지터에는 적용만 위임한다.

### Settings.Display — [화면 설정 API 일람](DisplaySettings.md) 참조

| 소비자 | 용도 |
|---|---|
| 설정 앱 `displayClient` | Display 설정 UI 읽기/쓰기 |

### Settings.Inputs (`org.pane.Settings.Inputs`)

| 메서드/시그널 | 방향 |
|---|---|
| `GetTapToClick() → b` | 조회 |
| `SetTapToClick(b) → b` | 저장 후 컴포지터에 적용 |
| `TapToClickChanged()` | 변경 알림 |

| 소비자 | 용도 |
|---|---|
| 설정 앱 `inputClient` | Inputs 설정 UI 읽기/쓰기 |

### Settings.Shell (`org.pane.Settings.Shell`)

| 메서드/시그널 | 방향 | 값 |
|---|---|---|
| `GetBarPosition() → s` / `SetBarPosition(s) → b` | 조회/저장 | `"top"` / `"bottom"` |
| `GetBarMonitors() → s` / `SetBarMonitors(s) → b` | 조회/저장 | `"primary"` / `"all"` |
| `BarPositionChanged()` / `BarMonitorsChanged()` | 변경 알림 | |

| 소비자 | 용도 |
|---|---|
| 설정 앱 `shellClient` | Shell 설정 UI 읽기/쓰기 |
| 셸 `ShellSettings` | 읽기 전용 구독, 바 위치·모니터 모드 실시간 반영 |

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
```

## 생명주기 규칙

- 컴포지터가 데몬을 먼저 띄우고, 데몬 버스 이름(`org.pane.Settings`) 소유를
  확인한 뒤 셸을 띄운다. 소유 확인 실패는 즉시 종료한다.
- 데몬 시작 실패와 bus 이름 미소유는 모두 fatal이다. 명시적 opt-out
  (`PANE_NO_SETTINGS_DAEMON=1`)만 예외다.
- 셸은 데몬 값 없이 바를 띄우지 않는다. 데몬 부재는 조용히 기본값으로
  동작하지 않고, 설정 도착 전까지 바가 없다.
