# 개발 요청 37: 셸 제어 패널 (Wi-Fi / Bluetooth / 자동회전 / 밝기)

## 사용자 요구 (원문 요약)

- 컴포지터의 제어 패널을 만든다.
- 제어 프로그램(= 기존 `pane-settings-daemon`)이 실제로 무선 네트워크,
  블루투스, 화면 자동회전, 밝기 설정을 할 수 있게 만든다.
- 그 기능을 DBus API로 노출한다.
- 셸의 제어 패널(`shell/ui/ControlPanel.qml`)은 그 API로 제어한다.
- 이번 단계는 계획 수립만. 기준 브랜치는 최신 브랜치 `qt`.

## 현재 상태 (`qt` 브랜치 코드·문서 확인 결과)

- 데몬: `settings-daemon/` (`pane-settings-daemon`, Qt6 Core + QtDBus,
  `QCoreApplication`). 세션 버스 이름 `org.pane.Settings`.
  - 기존 오브젝트: `/org/pane/Settings/Display`(`DisplayService`),
    `/org/pane/Settings/Inputs`(`InputService`), `/org/pane/Settings/Shell`(`ShellService`).
  - 패턴: 서비스 클래스 = `QObject` + `Q_CLASSINFO("D-Bus Interface", ...)`,
    `public slots`의 `GetX()/SetX()` 메서드 + `XChanged()` 시그널,
    `Daemon::start()`에서 `registerObject(ExportAllSlots | ExportAllSignals)`.
  - 저장: `SettingsStore` (`~/.config/pane/display-settings.json`).
  - 기동: 컴포지터가 `SettingsDaemonProcess`로 띄움 (`docs/display/ProcessLifecycle.md`).
- 자동회전: **이미 구현됨.** `SensorMonitor`가 iio-sensor-proxy
  (`net.hadess.SensorProxy`)를 구독하고, 모니터별 `auto_rotate` /
  `rotation_offset` 저장값에 따라 컴포지터 `org.pane.Compositor.Display`
  `ApplyOutput`으로 transform을 적용. 켜고 끄는 API는
  `org.pane.Settings.Display.ApplyOutput(name, {"auto_rotate": b})`.
- 컴포지터 D-Bus: sd-bus (`DisplayDbus`, `InputDbus`, `WindowsDbus`, `ShellDbus`).
  이번 작업에서 컴포지터 변경은 필요 없음 (회전 실행 API가 이미 있음).
- 셸: Qt Quick. `ShellSettings`가 데몬 클라이언트 선례
  (`QDBusInterface` 호출 + 변경 시그널 구독 + `serviceOwnerChanged`로 데몬 재기동 감지).
  `ControlPanel.qml`의 Wi-Fi/Bluetooth 버튼과 밝기 슬라이더는 플레이스홀더
  (값 하드코딩, 아무 데도 연결 안 됨). 자동회전 버튼은 없음.
- 밝기, Wi-Fi, Bluetooth, 볼륨 관련 코드는 저장소에 0건.

## 기능별 실제 수행 방법 (문서 기준)

| 기능 | 수행 주체 | 방법 | 참고 문서 |
| --- | --- | --- | --- |
| Wi-Fi 켜기/끄기 | NetworkManager | NetworkManagerQt `NetworkManager::setWirelessEnabled(bool)`, `isWirelessEnabled()`, `isWirelessHardwareEnabled()` | api.kde.org NetworkManagerQt `namespaceNetworkManager` |
| Wi-Fi 목록/스캔 | NetworkManager | `WirelessDevice::requestScan()`, `networks()`, `activeAccessPoint()`, 시그널 `networkAppeared/Disappeared`, `activeAccessPointChanged` | api.kde.org `NetworkManager::WirelessDevice` |
| Wi-Fi 연결/해제 | NetworkManager | 저장된 연결: `activateConnection()`, 새 연결: `addAndActivateConnection()`, 해제: `deactivateConnection()` | 위와 같음 |
| Bluetooth 켜기/끄기 | BlueZ | BluezQt `Adapter::setPowered()`, `Manager::setBluetoothBlocked()` | api.kde.org BluezQt `Adapter`, `Manager` |
| Bluetooth 검색/목록 | BlueZ | `Adapter::startDiscovery()/stopDiscovery()`, `devices()`, `Manager::deviceAdded/Removed/Changed` | 위와 같음 |
| Bluetooth 페어링/연결/삭제 | BlueZ | `Device` pair/connect/disconnect, `Adapter::removeDevice()`, 페어링 확인용 Agent 등록 | 구현 전 BluezQt `Device`, `Agent`, `Manager` 문서 정독 |
| 밝기 읽기 | 커널 | `/sys/class/backlight/<name>/brightness`, `max_brightness` | systemd `org.freedesktop.login1(5)` 가 범위 기준으로 `max_brightness` 지정 |
| 밝기 쓰기 | systemd-logind | 시스템 버스 `org.freedesktop.login1.Session.SetBrightness(s subsystem="backlight", s name, u brightness)` — 비특권 프로세스용 | man7 `org.freedesktop.login1(5)` |
| 자동회전 | 기존 데몬 | 기존 `auto_rotate` 경로 재사용 | `docs/display/AutoRotate.md` |

괄호 안 라이브러리 사용 여부는 아래 "결정 필요" A, B. 사용하지 않으면
같은 일을 QtDBus로 NetworkManager / BlueZ D-Bus API에 직접 호출한다.

## 구현 계획

### 1. 데몬 확장 (`settings-daemon/`)

기존 `ShellService`/`InputService`와 같은 패턴으로 서비스 3개 추가. 파일 분리.

- `NetworkService` → `/org/pane/Settings/Network`, 인터페이스 `org.pane.Settings.Network`
  - `GetWifiAvailable() → b` (무선 장치 존재 + 하드웨어 스위치 켜짐)
  - `GetWifiEnabled() → b`, `SetWifiEnabled(b) → b`
  - `GetActiveNetwork() → a{sv}` (`ssid`, `strength`, `state`)
  - `GetNetworks() → aa{sv}` (`ssid`, `strength`, `secured`, `known`)
  - `RequestScan() → b`
  - `Connect(s ssid, s password) → b` (저장된 연결이면 password 무시)
  - `Disconnect() → b`
  - 시그널: `WifiEnabledChanged()`, `ActiveNetworkChanged()`, `NetworksChanged()`
- `BluetoothService` → `/org/pane/Settings/Bluetooth`, 인터페이스 `org.pane.Settings.Bluetooth`
  - `GetAvailable() → b`, `GetPowered() → b`, `SetPowered(b) → b`
  - `GetDiscovering() → b`, `StartDiscovery() → b`, `StopDiscovery() → b`
  - `GetDevices() → aa{sv}` (`address`, `name`, `icon`, `paired`, `connected`)
  - `Pair(s address) → b`, `Connect(s address) → b`, `Disconnect(s address) → b`, `Forget(s address) → b`
  - 페어링 확인: 시그널 `PairingRequested(s address, s kind, u passkey)` + 메서드 `ReplyPairing(s address, b accept) → b`
  - 시그널: `PoweredChanged()`, `DiscoveringChanged()`, `DevicesChanged()`
- `BrightnessService` → `/org/pane/Settings/Brightness`, 인터페이스 `org.pane.Settings.Brightness`
  - 모니터별 API (아래 "사용자 답변 반영" 참조): `GetMonitors()`,
    `GetBrightness(s output)`, `SetBrightness(s output, d)`, `BrightnessChanged(s output)`
  - 백엔드 분리: `BacklightDevice` (sysfs 판독 + logind `SetBrightness` 호출).
    외부 모니터용 `DdcDevice` 별도 파일. 0.0–1.0 ↔ raw 변환은 순수 함수로 분리해 단위 테스트.
- `AudioService` (볼륨, 아래 "사용자 답변 반영" 참조).
- 자동회전: 새 서비스 없음. 셸이 기존 `org.pane.Settings.Display`
  (`GetOutputs`, `GetOutput`의 `auto_rotate`, `ApplyOutput`, `OutputChanged`)를 그대로 사용.
  적용 대상은 내장 화면 (아래 "사용자 답변 반영" 참조).
- `Daemon`: 위 서비스 생성·`registerObject` 추가. 시작 시 NetworkManager /
  BlueZ / backlight 부재는 fatal이 아님 (`SensorMonitor`처럼 로그 남기고
  해당 기능 `Available=false`).
- 저장: Wi-Fi/Bluetooth 상태와 Wi-Fi 비밀번호는 NetworkManager/BlueZ가
  스스로 보존하므로 JSON에 넣지 않음. 밝기는 모니터 ID 항목에 저장.
- `settings-daemon/CMakeLists.txt`: 소스·테스트 추가, 선택한 라이브러리 링크.

### 2. 셸 연동 (`shell/`)

- 데몬 클라이언트 3개 + 회전용 1개, `ShellSettings`와 같은 패턴
  (`QDBusInterface`, 변경 시그널 구독, `serviceOwnerChanged` 재조회),
  QML 프로퍼티/`Q_INVOKABLE`로 노출. 파일 분리:
  `NetworkControl`, `BluetoothControl`, `BrightnessControl`, `RotationControl`, `AudioControl`.
- `ControlPanel.qml`:
  - Wi-Fi / Bluetooth 버튼: `checked`를 클라이언트 값에 바인딩,
    클릭 시 `Set…` 호출. 사용 불가면 `enabled: false`.
  - 자동회전 버튼 추가 (`RotationControl`).
  - 밝기: 모니터 선택 + 슬라이더, 드래그 중 호출 간격 제한.
  - 볼륨 슬라이더: `AudioControl` 바인딩.
  - Night Light / 방해 금지는 이번 범위 밖이라 그대로 둠.
- 목록 화면 (새 QML 파일로 분리): `WifiPage.qml` (네트워크 목록,
  비밀번호 입력), `BluetoothPage.qml` (장치 목록, 페어링 확인).
  제어 패널 안에서 `StackView`로 전환.
- `shell/CMakeLists.txt`: 소스·QML 파일 추가.

### 3. 문서

- `docs/Dbus.md` 서비스 표와 데이터 흐름에 Network / Bluetooth / Brightness 추가.
- 인터페이스별 상세 문서 `docs/controls/*.md` 신규 (기존 `docs/display/` 형식).
- `Readme.md` 빌드 요구 패키지 갱신 (라이브러리 채택 시).

### 4. 검증

- 단위 테스트: 밝기 변환 함수, 서비스 입력 검증 (기존 `ShellServiceTest` 형식).
- 셸 QML 테스트: 제어 패널 바인딩 (`tst_shell.qml`).
- `busctl --user call org.pane.Settings /org/pane/Settings/...`로 API 확인.
- 실제 Wi-Fi / Bluetooth / backlight / 센서 동작은 사용자 실기기 확인 필요
  (이 개발 환경에는 하드웨어 없음).

## 사용자 답변 반영 (2026-12-18)

- 자동회전 버튼: **내장 화면을 인식해서** 그 화면의 `auto_rotate`를 바꾼다.
  - 인식 방법(계획): 컴포지터 `GetOutput`의 `name`(DRM 커넥터 이름)이 내장 패널
    커넥터 종류(`eDP`, `LVDS`, `DSI`)로 시작하면 내장 화면. 구현 전 wlroots/커널
    DRM 문서로 커넥터 이름 규칙을 확인한다.
  - 내장 화면이 없으면(중첩 실행, 데스크톱) 버튼 비활성화.
  - 데몬에 `org.pane.Settings.Display`와 별개로 판정 결과를 내보낼지,
    셸에서 판정할지는 데몬 쪽(정책 소유자)으로 둔다:
    `GetOutput`에 `internal` 키(b) 추가.
- 밝기: **모니터 선택 지원.** 제어 패널 밝기 슬라이더 위에 모니터 선택.
  - 내장 화면: `/sys/class/backlight` + logind `Session.SetBrightness`.
  - 외부 모니터: DDC/CI (VCP 코드 0x10 = 밝기). 방법은 결정 필요 C.
  - API 변경: `GetMonitors() → aa{sv}` (`output`, `monitor_id`, `kind`=`backlight|ddc`),
    `GetBrightness(s output) → d`, `SetBrightness(s output, d) → b`,
    `BrightnessChanged(s output)`.
- 밝기 저장: systemd-backlight는 `/var/lib/systemd/backlight/`에 종료 시 저장,
  부팅 시 복원하지만 backlight/LED 장치만 다루고 외부 모니터는 대상이 아니다.
  → 데몬 JSON의 모니터 ID 항목에 `brightness`(0.0–1.0) 키로 저장하고,
  시작·핫플러그 때 다시 적용한다 (기존 "데몬이 모든 설정의 단일 소유자" 규칙과 일치).
- 범위: **볼륨 포함.** Night Light, 방해 금지는 이번 범위에서 제외(플레이스홀더 유지).
  - 데몬에 `AudioService` → `/org/pane/Settings/Audio`, `org.pane.Settings.Audio`:
    `GetAvailable() → b`, `GetVolume() → d`, `SetVolume(d) → b`,
    `GetMuted() → b`, `SetMuted(b) → b`, 시그널 `VolumeChanged()`, `MutedChanged()`.
    대상은 기본 출력 장치. 백엔드는 결정 필요 D.

## 결정 필요 (각각 따로 답변 요청)

A. Wi-Fi: NetworkManagerQt 사용 / QtDBus 직접 호출.
B. Bluetooth: BluezQt 사용 / QtDBus 직접 호출.
C. 외부 모니터 밝기: `ddcutil-service`(세션 버스 D-Bus 서비스, 링크 불필요) 호출 /
   `libddcutil` 직접 링크.
D. 볼륨 백엔드: PulseAudio 클라이언트 라이브러리 `libpulse`(PipeWire에서는
   pipewire-pulse로 동작) / KDE `PulseAudioQt` / PipeWire 네이티브 `libpipewire`.

## 변경 예정 파일 (사용자 승인 필요)

- `settings-daemon/`: `CMakeLists.txt`, `Daemon.hpp/.cpp`, 신규
  `NetworkService`, `BluetoothService`, `BrightnessService`, `BacklightDevice` (+ 테스트)
- `shell/`: `CMakeLists.txt`, `ui/ControlPanel.qml`, `ShellApplication.cpp`(QML 등록),
  신규 `NetworkControl`, `BluetoothControl`, `BrightnessControl`, `RotationControl`,
  `ui/WifiPage.qml`, `ui/BluetoothPage.qml`, `tests/tst_shell.qml`
- `docs/Dbus.md`, 신규 `docs/controls/*.md`, `Readme.md`
- 컴포지터: 변경 없음

## 사용자 답변 반영 2 (2026-12-18)

- 밝기·볼륨 장치 선택: 슬라이더 오른쪽 작은 햄버거 버튼 → 누르면 장치 목록.
- 밝기 저장: 데몬 JSON 저장 확정.
- Wi-Fi/Bluetooth 라이브러리: LXQt가 KDE 의존성을 갖는지 확인 후 결정.
- 모든 결정 사항(앞으로도)은 `docs/design/ControlPanel.md`에 이유와 함께 기록한다.
- 결정: Wi-Fi = NetworkManagerQt, Bluetooth = BluezQt (KDE Frameworks 의존 허용).
- 결정: 외부 모니터 밝기 = ddcutil-service (D-Bus), 볼륨 = libpulse.

## Result (2026-12-18)

- 데몬: `OutputKind`, `NetworkService`, `BluetoothService`+`PairingAgent`, `BrightnessService`
  (`BacklightDevice`, `DdcClient`, `BrightnessScale`), `AudioService`+`PulseAudioClient`,
  `SettingsStore` `brightness` 섹션, `DisplayService.GetOutput`의 `internal` 키.
- 셸: `SettingsClient` 기반 `NetworkControl`, `BluetoothControl`, `BrightnessControl`,
  `AudioControl`, `RotationControl`; `ControlPanel.qml`, `DeviceSlider.qml`, `WifiPage.qml`, `BluetoothPage.qml`.
- 검증: 데몬·셸·설정 앱 빌드 경고 0 (Qt 6.10, KF6 6.10 소스 빌드 환경). 데몬 단위 테스트
  `pane-output-kind`, `pane-brightness-scale` 추가·통과, 기존 데몬 테스트 통과. 셸 QML 테스트
  `test_controlPanel*` 4개 개별 통과. 전체 `pane-shell-ui`는 이 환경에서 변경 전에도 실패
  (`test_allAppsClockAnimation(portrait)`부터 연쇄 실패). dbus-run-session에서 데몬 기동 후
  4개 인터페이스 노출·호출 확인 (하드웨어 없음 → 모두 unavailable 응답).
- 실기기 확인 필요: Wi-Fi/Bluetooth/backlight/DDC/볼륨 실제 동작.
