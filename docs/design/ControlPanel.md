# 설계 문서: 셸 제어 패널 (Wi-Fi / Bluetooth / 자동회전 / 밝기 / 볼륨)

- 관련 요청: `prompts/dev-prompt-37.md`
- 기준 브랜치: `qt`
- 상태: 1차 구현 완료 (2026-12-18). 결정이 내려질 때마다 이 문서의 "결정 기록"에 추가한다.
- API 상세: [빠른 제어 D-Bus API](../controls/QuickControlsDbus.md)

## 목표

- `pane-settings-daemon`이 Wi-Fi, Bluetooth, 자동회전, 밝기, 볼륨을 실제로 제어한다.
- 데몬은 그 기능을 세션 버스 D-Bus(`org.pane.Settings`)로 노출한다.
- 셸의 `ControlPanel.qml`은 그 D-Bus API만 사용해 제어한다.

## 구조

```
셸 ControlPanel.qml
  └─(세션 버스)─▶ pane-settings-daemon (org.pane.Settings)
                    ├─ Network   ─▶ NetworkManager (시스템 버스)
                    ├─ Bluetooth ─▶ BlueZ (시스템 버스)
                    ├─ Brightness─▶ 내장: sysfs + logind / 외부: DDC/CI
                    ├─ Audio     ─▶ 사운드 서버
                    └─ Display(기존) ─▶ 컴포지터 org.pane.Compositor.Display
```

컴포지터는 변경하지 않는다. 화면 회전 실행 API(`ApplyOutput`의 `transform`)가 이미 있다.

## 결정 기록

각 항목: 결정 / 이유 / 결정일.

### D1. 기존 데몬을 확장한다 (새 프로세스를 만들지 않는다)

- 결정: 새 서비스는 `settings-daemon/`에 `NetworkService`, `BluetoothService`,
  `BrightnessService`, `AudioService`로 추가하고 `/org/pane/Settings/<이름>`에 노출한다.
- 이유: `qt` 브랜치에 이미 QtDBus 기반 데몬과 서비스 패턴
  (`Get/Set` 메서드 + `Changed` 시그널, `Daemon::start()`에서 `registerObject`)이 있고,
  Readme의 책임 분리상 데몬이 정책 제공자다. 같은 패턴을 따르면 셸·설정 앱이
  같은 방식으로 붙는다.
- 결정일: 2026-12-18

### D2. 자동회전은 기존 구현을 재사용하고, 제어 패널 버튼은 내장 화면에 적용한다

- 결정: 새 회전 서비스를 만들지 않는다. 버튼은 내장 화면을 인식해서
  그 화면의 `auto_rotate`만 `org.pane.Settings.Display.ApplyOutput`으로 바꾼다.
  내장 화면 판정은 데몬이 하고 `GetOutput`에 `internal`(b) 키로 노출한다.
  내장 화면이 없으면 버튼을 비활성화한다.
- 이유: 자동회전(`SensorMonitor`, 모니터별 `auto_rotate`/`rotation_offset`)은 이미 구현돼 있다.
  가속도계는 기기 본체에 있으므로 자동회전이 의미 있는 화면은 내장 화면이다 (사용자 지시).
  판정을 데몬에 두는 이유는 데몬이 정책 소유자이기 때문이다.
- 판정 방법(계획): 출력 이름(DRM 커넥터 이름)이 `eDP`, `LVDS`, `DSI`로 시작하면 내장.
  구현 전에 wlroots/커널 DRM 문서로 이름 규칙을 확인한다.
- 결정일: 2026-12-18

### D3. 밝기는 모니터별로 제어한다

- 결정: 내장 화면은 `/sys/class/backlight`에서 읽고 logind
  `org.freedesktop.login1.Session.SetBrightness("backlight", name, value)`로 쓴다.
  외부 모니터는 DDC/CI(VCP 코드 0x10)로 제어한다. 외부 모니터 접근 방식은 미결(D9).
- 이유: 사용자가 모니터 선택을 원했다. logind `SetBrightness`는 비특권 프로세스가
  밝기를 바꾸도록 만든 API라 데몬에 root 권한이 필요 없다.
- 결정일: 2026-12-18

### D4. 밝기·볼륨 장치 선택 UI는 슬라이더 오른쪽의 작은 햄버거 버튼

- 결정: 밝기 슬라이더 오른쪽에 작은 햄버거 버튼을 두고, 누르면 장치(모니터) 목록이 뜬다.
  볼륨 슬라이더도 같은 방식으로 출력 장치 목록을 띄운다. 슬라이더는 선택된 장치를 제어한다.
- 이유: 사용자 지시. 패널 공간을 차지하지 않고 평소에는 슬라이더 하나만 보인다.
- 결정일: 2026-12-18

### D5. 밝기 값은 데몬 JSON에 저장한다

- 결정: 데몬 JSON의 최상위 `brightness` 섹션에 모니터 ID를 키로 0.0–1.0 값을 저장하고,
  데몬 시작·핫플러그 때 다시 적용한다.
- 저장 위치 변경(구현 중, 2026-12-18): 처음 계획은 `monitors.<id>.brightness`였다. 그러나
  `monitors` 항목은 `Daemon::applyStoredConfigs`가 컴포지터 `ApplyOutput`으로 그대로 보내고,
  컴포지터(`DisplayConfigWire.cpp`)는 모르는 키가 있으면 설정 전체를 거부한다. 또
  `SettingsStore`가 `monitors` 항목을 읽을 때 정해진 키만 남긴다. 그래서 별도 섹션으로 분리했다.
- 이유: systemd-backlight는 `/var/lib/systemd/backlight/`에 저장·복원하지만
  backlight/LED 장치만 다루고 외부 모니터는 다루지 않는다. 데몬 JSON은 모니터 ID별로
  모든 화면을 같은 방식으로 저장할 수 있고, "데몬이 모든 설정의 단일 소유자"라는
  기존 규칙(`docs/Dbus.md`)과도 일치한다. 사용자도 JSON 저장을 선택했다.
- 결정일: 2026-12-18

### D6. 범위: 볼륨은 포함, Night Light와 방해 금지는 미룬다

- 결정: `AudioService`(`org.pane.Settings.Audio`)를 추가한다. Night Light와
  방해 금지 버튼은 플레이스홀더로 남긴다.
- 이유: 사용자 지시.
- 결정일: 2026-12-18

### D7. Wi-Fi/Bluetooth 상태와 Wi-Fi 비밀번호는 데몬 JSON에 저장하지 않는다

- 결정: 켜짐/꺼짐, 연결 프로필, 페어링 정보는 NetworkManager/BlueZ가 보존하는 값을 그대로 쓴다.
- 이유: 두 서비스가 이미 자체 저장소를 가지므로 데몬이 따로 저장하면 값이 두 군데로 갈라진다.
- 결정일: 2026-12-18 (계획 단계, 사용자 확인 전)

### D8. Wi-Fi는 KDE Frameworks `NetworkManagerQt`를 사용한다

- 결정: `NetworkService`는 `KF6::NetworkManagerQt`(openSUSE `kf6-networkmanager-qt-devel`)로 구현한다.
- 이유: NetworkManager 장치·AP 목록, 변경 추적, 연결 설정(`a{sa{sv}}`) 조립을 라이브러리가 맡아
  QtDBus 직접 호출보다 코드가 줄어든다. Plasma 데스크톱 없이 Qt 위에서 동작한다.
  LXQt 진영의 nm-tray도 같은 라이브러리를 필수 의존성으로 쓰고, lxqt-panel도
  KDE Frameworks(`KF6WindowSystem`)에 의존하므로 KDE Frameworks 의존이 경량 데스크톱에서도
  일반적임을 확인했다. 사용자가 이 근거로 채택을 결정했다.
- 근거: nm-tray `CMakeLists.txt`(`find_package(KF6NetworkManagerQt ... REQUIRED)`), nm-tray README,
  lxqt-panel `CMakeLists.txt`(`find_package(KF6WindowSystem ... REQUIRED)`).
- 결정일: 2026-12-18

### D9. Bluetooth는 KDE Frameworks `BluezQt`를 사용한다

- 결정: `BluetoothService`는 `KF6::BluezQt`(openSUSE `kf6-bluez-qt-devel`)로 구현한다.
- 이유: 어댑터·장치 추가/삭제 추적과 페어링 확인용 Agent 객체의 D-Bus 등록을 라이브러리가 맡는다.
  LXQt에는 자체 Bluetooth 도구가 없고(Lubuntu는 GTK 앱 Blueman 사용), Qt 기반
  Bluetooth 관리자(Bluejay)는 `KF6 BluezQt`를 쓴다. D8과 같은 이유로 사용자가 채택을 결정했다.
- 결정일: 2026-12-18

### D10. 외부 모니터 밝기는 `ddcutil-service`를 D-Bus로 호출한다

- 결정: `BrightnessService`의 외부 모니터 경로는 세션 버스
  `com.ddcutil.DdcutilService` (`/com/ddcutil/DdcutilObject`, `com.ddcutil.DdcutilInterface`)를
  QtDBus로 호출한다. `Detect`/`ListDetected`의 EDID로 모니터를 식별하고,
  `GetVcp`/`SetVcp`로 VCP 0x10(밝기)을 읽고 쓰며, `VcpValueChanged` 시그널을 구독한다.
- 이유: 프로젝트의 모든 프로세스 간 통신이 D-Bus라는 기존 원칙(`docs/Dbus.md`)과 맞고,
  데몬에 C 라이브러리를 링크하지 않아도 된다. D-Bus 활성화로 필요할 때 자동 기동된다.
  Tumbleweed 패키지가 있다. 사용자 선택.
- 전제: `i2c-dev` 모듈 로드와 `/dev/i2c-*` 접근 권한이 필요하다. 없으면 서비스가
  `I2cDevNoModule`/`I2cDevNoPermissions` 오류를 돌려주므로 외부 모니터 밝기를 사용 불가로 표시한다.
- 결정일: 2026-12-18

### D11. 볼륨은 `libpulse`로 구현한다

- 결정: `AudioService`는 PulseAudio 클라이언트 라이브러리 `libpulse`를 사용한다.
  기본 출력 장치와 출력 장치 목록(D4의 햄버거 목록)을 다룬다.
- 이유: PipeWire 환경에서도 pipewire-pulse를 통해 같은 API로 동작하고,
  lxqt-panel 볼륨 플러그인도 같은 방식(`VOLUME_USE_PULSEAUDIO`)이다. 사용자 선택.
- 구현 시 확인할 것: libpulse 메인 루프를 Qt 이벤트 루프와 함께 돌리는 방법은
  구현 전에 PulseAudio 공식 API 문서로 확인한다.
- 결정일: 2026-12-18

### D12. 셸은 데몬 클라이언트 공통 기반 클래스를 둔다

- 결정: 셸에 `SettingsClient`(QDBusInterface 생성, 데몬 시그널 구독, 데몬 재기동 감지,
  `aa{sv}` 변환)를 두고 `NetworkControl`, `BluetoothControl`, `BrightnessControl`,
  `AudioControl`, `RotationControl`이 상속한다.
- 이유: 기존 `ShellSettings`와 같은 방식(동기 호출 + 시그널이 오면 다시 읽기)을 5번 반복하지 않기 위해서다.
  `ShellSettings`는 이미 동작하는 코드라 건드리지 않았다.
- 결정일: 2026-12-18

### D13. 슬라이더 쓰기는 60ms 간격으로 모으고, 드래그 중에는 데몬 값으로 덮어쓰지 않는다

- 결정: 밝기·볼륨 슬라이더 값은 셸에서 60ms 단위로 마지막 값만 데몬에 보낸다.
  슬라이더를 누르고 있는 동안에는 데몬에서 온 값으로 슬라이더를 되돌리지 않는다.
- 이유: DDC/CI 쓰기는 느리고 데몬은 쓰기마다 JSON을 저장하므로 드래그 이벤트를 모두 보내면 밀린다.
  드래그 중 되돌림은 손가락과 슬라이더가 따로 노는 현상을 만든다.
- 결정일: 2026-12-18

### D14. 외부 모니터와 DDC 장치는 EDID의 모델명·시리얼로 짝짓는다

- 결정: 컴포지터 `GetOutput`의 `model`+`serial`이 ddcutil-service `Detect`의
  `model_name`+`serial_number`와 같으면 같은 모니터. 시리얼이 없으면 그 모델의 DDC 모니터가
  하나뿐일 때만 짝짓는다. DDC 쪽 주소는 display number가 아닌 EDID(base64)로 지정한다.
- 이유: 두 값 모두 모니터 EDID에서 나오므로 커넥터·연결 순서가 바뀌어도 같다. ddcutil-service 문서상
  display number는 재검출 때 바뀔 수 있어 EDID 지정이 안정적이다. 같은 모델 여러 대를 시리얼 없이
  구분할 방법은 없으므로 잘못 짝짓기보다는 제어 대상에서 뺀다.
- 결정일: 2026-12-18

### D15. Bluetooth 페어링 Agent는 DisplayYesNo, 페어링 성공 시 신뢰 지정 후 연결

- 결정: 데몬이 BluezQt Agent를 `DisplayYesNo` 기능으로 등록하고 기본 Agent를 요청한다. 숫자 확인·
  상대 요청은 `PairingRequested` 시그널로 셸에 넘기고 셸이 사용자에게 묻는다. 이미 페어링된 장치의
  서비스 요청은 자동 허용한다. 페어링이 끝나면 장치를 trusted로 지정하고 연결한다.
- 이유: 터치 기기 기준으로 확인 버튼만으로 끝나는 방식(DisplayYesNo)이 가장 단순하다. 페어링 직후
  연결과 trusted 지정이 없으면 사용자가 매번 다시 연결해야 한다.
- 결정일: 2026-12-18

### D16. Wi-Fi 새 연결은 WPA-PSK, WPA3 전용 AP는 SAE

- 결정: 저장된 프로필이 없는 보안 네트워크는 비밀번호로 새 프로필을 만든다. AP가 RSN에 SAE만
  알리면 `SAE`, 아니면 `WpaPsk`로 만든다. 기업용(802.1X) 네트워크는 이번 범위에서 제외.
- 이유: 가정·일반 AP 대부분을 덮는 최소 구성이다.
- 결정일: 2026-12-18

### D17. 셸 목록은 키 기준으로 바뀐 행만 갱신한다

- 결정: Wi-Fi 목록과 Bluetooth 기기 목록을 `QVariantList` 속성 대신 `KeyedListModel`
  (`QAbstractListModel`, Wi-Fi는 `ssid`, Bluetooth는 `address`가 키)로 노출한다. 새 목록이 오면
  없어진 행 삭제, 새 행 삽입, 순서 이동, 값이 바뀐 행만 `dataChanged`를 보낸다.
  역할은 `row` 하나이고, Qt 문서("If the model has only one named role, the modelData role contains
  the same data as the named role")에 따라 델리게이트는 기존처럼 `modelData`를 쓴다.
- 이유: Qt 문서상 QVariantList 모델은 내용 변경을 뷰가 알 수 없어 통째로 다시 설정해야 하고, 그러면
  모든 행이 다시 만들어진다. 사용자가 행을 누르는 사이 행이 삭제되면 `clicked`가 발생하지 않아
  연결 요청이 사라진다. 바뀌지 않은 행 객체가 유지되면 이 문제가 없다.
  (사용자 보고: "새로고침이 너무 잦고, 연결도 못하고 있어", 2026-12-18)
- 결정일: 2026-12-18

### D18. 셸은 상태 신호에는 상태만, 목록 신호에는 목록만 다시 읽는다

- 결정: `SettingsClient::watch(signal, slot)`를 추가해 `NetworkControl`은 `NetworksChanged`에만
  `GetNetworks`, `BluetoothControl`은 `DevicesChanged`에만 `GetDevices`를 부른다. 다른 신호는 상태만 다시 읽는다.
  데몬이 다시 뜨면 전부 다시 읽는다. (D12의 "시그널이 오면 다시 읽기"를 나눈 것)
- 이유: 연결 중 상태 변화마다 목록까지 다시 받을 이유가 없다.
- 결정일: 2026-12-18

### D19. 데몬 목록 신호는 보이는 값이 바뀔 때만, 300ms로 모아 보낸다

- 결정: Bluetooth는 `BluezQt::Manager::deviceChanged`를 쓰지 않고 기기별 `nameChanged`,
  `friendlyNameChanged`, `iconChanged`, `pairedChanged`, `connectedChanged`와 기기 추가·삭제만
  `DevicesChanged`로 잇는다. Wi-Fi는 AP 등장·사라짐, 활성 AP 변경, 사용 가능 프로필 변경을
  `NetworksChanged`로 잇는다. 둘 다 첫 변경 후 300ms 뒤 한 번 보낸다(타이머를 다시 시작하지 않아
  긴 검색 중에도 300ms마다 갱신된다). `ActiveNetworkChanged`는 `GetActiveNetwork()` 값이 바뀔 때만 보낸다.
- 이유: BluezQt 문서상 `deviceChanged`는 기기 속성이 하나라도 바뀌면 발생하고, 검색 중에는 화면에
  보이지 않는 RSSI가 계속 바뀐다. 스캔은 AP를 하나씩 알려와서 그대로 보내면 짧은 시간에 신호가 몰린다.
  300ms는 목록이 늦게 보인다고 느끼지 않을 정도이면서 몰린 신호를 한 번으로 줄이는 값으로 정했다.
- 결정일: 2026-12-18

### D20. 연결 실패는 데몬 로그에만 남긴다

- 결정: NetworkManager `activateConnection`/`addAndActivateConnection`/`deactivateConnection`,
  BlueZ `connectToDevice`/`disconnectFromDevice`/`removeDevice`의 오류 응답과 Wi-Fi 장치의
  `Failed` 상태(NetworkManager가 알려주는 이유 포함)를 `qWarning`으로 남긴다. 셸에 결과를 알리는
  API는 추가하지 않는다.
- 이유: 이전에는 오류 응답을 버려서 연결 실패 원인을 알 수 없었다. 셸 표시는 요청 범위 밖이다.
- 결정일: 2026-12-18

### D21. Plasma가 저장한 Wi-Fi 비밀번호는 데몬의 비밀 에이전트가 사용자에게 묻는다

- 결정: 데몬에 NetworkManager 비밀 에이전트(`WifiSecretAgent`, NetworkManagerQt `SecretAgent`,
  id `org.pane.Settings.WifiSecretAgent`)를 둔다. `802-11-wireless-security`의 WPA-PSK/SAE 비밀번호 요청이
  사용자 상호작용 허용(`AllowInteraction`/`RequestNew`)으로 오면 `PasswordRequested(ssid)`로 셸에 알리고, 셸의 Wi-Fi 페이지
  비밀번호 칸으로 묻는다. 받은 비밀번호를 NetworkManager에 돌려주고, 그 연결이 활성화되면 연결의 psk를 psk-flags 0
  (NetworkManager가 저장)으로 바꿔 다음부터는 묻지 않는다. 상호작용이 허용되지 않은 요청, 다른 종류의 비밀은 `NoSecrets`로 거절한다.
- 이유: plasma-nm은 기본으로 비밀번호를 에이전트 소유(psk-flags 1)로 두고 KWallet에 보관하며, 연결할 때 KDE 세션에서만 도는
  자기 비밀 에이전트가 건네준다(`plasma-nm/libs/editor/uiutils.cpp`, `kded/secretagent.cpp`). Pane 세션에는 그 에이전트가 없어
  KDE에서 저장한 네트워크에 연결할 수 없었다. KWallet을 직접 읽는 방법(QtKeychain)은 의존성과 KWallet 실행이 필요해 택하지 않았다.
  연결 성공 뒤에만 저장하는 이유는 틀린 비밀번호를 저장하지 않기 위해서다. 저장하면 그 연결은 KDE에서도 NetworkManager 저장 비밀번호로 동작한다.
  (사용자 보고: "KDE에서 이미 등록된 네트워크 접속이 안돼", 2026-12-19)
- 결정일: 2026-12-19

### D22. Wi-Fi 새 연결은 계속 모든 사용자용으로 만들고 인증은 인증 창이 맡는다

- 결정: `Connect`가 만드는 새 연결의 권한(permissions)은 지금처럼 비워 둔다(모든 사용자용). 이 동작은 polkit
  `settings.modify.system`(기본 `auth_admin_keep`)이라 관리자 인증이 필요하며, `pane-polkit-agent`가 묻는다(PolkitAgent.md).
- 이유: 사용자가 "내 계정용"으로 바꾸는 대신 인증 창을 먼저 만들라고 했다("인증창 기능부터 그럼 만들어야지", 2026-12-19).
- 결정일: 2026-12-19

### D23. Wi-Fi 목록 순서는 현재 연결 → 저장됨 → 나머지, 묶음 안은 이름순

- 결정: 데몬 `GetNetworks`가 `NetworkOrder::sortNetworks`로 정렬해 보낸다.
- 이유: NetworkManagerQt는 네트워크를 `QHash`에 두고 `networks()`가 그 순서를 그대로 돌려줘서(`wirelessdevice_p.h`),
  목록이 갱신될 때마다 순서가 바뀌었다. 신호 세기 순은 세기가 계속 변해 다시 뒤섞이므로 쓰지 않는다.
  (사용자 보고: "스캔 미친년마냥 도는거", 2026-12-19)
- 결정일: 2026-12-19

### D24. 목록 행마다 연결 상태와 실패 이유를 보여준다 (D20 대체)

- 결정: `GetNetworks` 항목에 `state`, `error`를, Bluetooth `GetDevices` 항목에 `state`(`pairing`/`connecting`), `error`를 넣는다.
  Wi-Fi 실패 이유는 장치 Failed 상태의 NetworkManager 이유를 사람이 읽는 문장으로 바꾼 것(비밀번호, 인증, IP 주소, 네트워크 없음,
  그 밖은 이유 이름)이나 D-Bus 호출 오류(권한 없음 등)다. Bluetooth는 BlueZ 호출의 오류 문장이다. 새 시도를 하거나 연결에 성공하면 지운다.
  셸은 행에 "Connecting…", "Connected", "Waiting for password…", "Pairing…", "Failed: <이유>"를 표시한다.
  D20(실패는 로그에만)은 이 결정으로 바뀐다. 로그는 계속 남긴다.
- 이유: 사용자 보고 "연결 상태를 알 수가 없어. 접속을 시도하고 있는지. 접속이 된 건지." (2026-12-19)
- 결정일: 2026-12-19

### D25. 상단 바의 "Controls" 버튼을 Wi-Fi 상태 아이콘으로 바꾼다

- 결정: 상단 바 버튼의 내용을 `WifiStatusIcon`(QML Canvas로 그린 부채꼴 3칸 + 점)으로 바꾼다. 상태는 연결됨(신호 세기
  `strength`를 25 단위로 0~3칸), 연결 중(깜빡임), 끊김, 꺼짐/장치 없음이다. 신호 세기는 `GetActiveNetwork`의 `strength`를
  `NetworkControl.activeStrength`로 받는다. 버튼을 누르면 지금처럼 빠른 설정 패널을 연다.
- 이유: 사용자 요구 "그냥 "Controls" 버튼이 아니라 GNOME 우측 상단처럼 네트워크 상태가 떠야 해" (2026-12-19).
  아이콘 테마에 기대지 않고 직접 그려서 테마가 없는 Pane 세션에서도 똑같이 보이게 한다.
- 결정일: 2026-12-19

### D26. 빠른 설정 Wi-Fi/Bluetooth 버튼 아래에 연결 정보를 작게 표시한다

- 결정: Wi-Fi 버튼은 연결되어 있으면 SSID, 연결 중이면 "Connecting to <SSID>…"를 아래 줄에 작게 표시한다.
  Bluetooth 버튼은 연결된 장치가 있으면 "<n> connected"를 표시한다. 개수는 셸 `BluetoothControl.connectedCount`가
  장치 목록의 `connected`를 세어 만든다(데몬 API 변경 없음).
- 이유: 사용자 요구 "Wifi 버튼도 연결되어 있으면 연결된 네트워크 이름 작게 떠야 하고. Bluetooth도 연결된 거 있으면 몇 개 연결되었는지 떠야 하고" (2026-12-19).
- 결정일: 2026-12-19

### D27. 빠른 설정 패널의 Close 버튼을 없앤다

- 결정: "Quick Controls" 제목 옆 Close 버튼을 삭제한다. 패널은 빈 곳을 누르거나 상단 바 버튼을 다시 눌러 닫는다.
- 이유: 사용자 요구 "Quick Control 옆에 Close 버튼도 제거해야 한다" (2026-12-19).
- 결정일: 2026-12-19

### D28. 비밀 에이전트는 Plasma가 키체인에 저장한 비밀번호를 먼저 읽는다 (D21 일부 대체)

- 결정: 데몬이 QtKeychain(Qt6Keychain)으로 plasma-nm과 같은 항목을 읽는다. 서비스 "Network Management",
  키 `{<연결 uuid>};<setting 이름>`, 값은 JSON(`{"psk":"..."}`, `{"password":"..."}`)이다(`WifiStoredSecrets`).
  `WifiSecretAgent`는 `802-11-wireless-security`(WPA-PSK/SAE)와 `802-1x`(EAP 비밀번호) 요청에 대해, `RequestNew`가 아니면
  먼저 키체인을 읽고 `Setting::needSecrets()`가 비면 그대로 답한다. 없거나 부족할 때만 D21처럼 사용자에게 묻는다
  (802-1x는 `password` 칸). D21의 "KWallet을 직접 읽지 않는다"는 이 결정으로 바뀐다. 입력받은 비밀번호를 연결 성공 뒤
  NetworkManager에 저장(flags 0)하는 동작은 그대로 두고, 802-1x `password`에도 같게 적용한다.
- 이유: 태블릿 확인 결과 Plasma 저장 네트워크는 모두 psk-flags=1이고 비밀번호는 KWallet에 있었다. Welcome_KAIST(PEAP)는
  에이전트가 802-1x를 거절해 "Wrong or missing password"로 실패했다. 사용자 요구 "등록된 네트워크인데 왜 내가 네트워크 비번을 또 넣어",
  라이브러리 승인 "qt6 keychain 써 그러면." (2026-12-19). plasma-nm `kded/secretagent.cpp`가 같은 방식으로 읽는다.
- 결정일: 2026-12-19

### D29. 데몬은 QtKeychain 저장소를 KWallet으로 지정한다

- 결정: `pane-settings-daemon` 시작 시 `QTKEYCHAIN_BACKEND`가 비어 있으면 `kwallet6`으로 설정한다(QtKeychain 자체의 저장소 지정 변수).
- 이유: QtKeychain은 `XDG_CURRENT_DESKTOP`이 KDE가 아니면 Secret Service(libsecret)를 먼저 고른다(`keychain_unix.cpp` `detectKeyringBackend`).
  Pane 세션에는 이 값이 없어 태블릿에서 gnome-keyring에 물었고, Plasma가 KWallet "Network Management" 폴더에 둔 비밀번호를 찾지 못했다
  (태블릿 확인: gnome-keyring-daemon이 `org.freedesktop.secrets` 소유, kwalletd6 미실행, Welcome_KAIST 계속 "Wrong or missing password").
  사용자 보고 "와이파이는 구현이 그냥 틀렸어" (2026-12-19).
- 결정일: 2026-12-19

### D30. 슬라이더의 데몬 값 바인딩은 눌렀을 때 값을 되돌리지 않는다

- 결정: `DeviceSlider`의 `Binding on value`에 `restoreMode: Binding.RestoreNone`을 둔다.
- 이유: 기본값(RestoreBindingOrValue)은 `when`이 거짓이 되는 순간(누름) 바인딩 이전 값을 되돌려 놓는다. 그 값이 Slider 초기값 0이라
  처음 터치하면 슬라이더가 0으로 튀었다(테스트 재현: 0.5 → 0). 사용자 보고 "컨트롤 패널 UI가 틀렸다", "초기값" (2026-12-19).
- 결정일: 2026-12-19

## 미결 사항

- 없음 (2026-12-18 기준).

## 참고 문서

- logind `SetBrightness`: https://man7.org/linux/man-pages/man5/org.freedesktop.login1.5.html
- systemd-backlight: https://man7.org/linux/man-pages/man8/systemd-backlight@.service.8.html
- NetworkManagerQt: https://api.kde.org/frameworks/networkmanager-qt/html/namespaceNetworkManager.html
- BluezQt Adapter: https://api.kde.org/frameworks/bluez-qt/html/classBluezQt_1_1Adapter.html
- ddcutil-service: https://manpages.opensuse.org/Tumbleweed/ddcutil-service/ddcutil-service.1.en.html
- QtKeychain: https://github.com/frankosterfeld/qtkeychain
- plasma-nm secret agent: https://invent.kde.org/plasma/plasma-nm/-/blob/master/kded/secretagent.cpp
