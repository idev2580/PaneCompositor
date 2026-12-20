# 설계 문서: 셸 제어 패널 (Wi-Fi / Bluetooth / 자동회전 / 밝기 / 볼륨)

- 관련 요청: `prompts/dev-prompt-37.md`
- 기준 브랜치: `qt`
- 상태: 1차 구현 완료 (2026-12-18). 결정이 내려질 때마다 이 문서의 "결정 기록"에 추가한다.
- API 상세: [빠른 제어 D-Bus API](../controls/QuickControlsDbus.md)

## 기본 아이디어

- 제어 패널은 알림 센터를 겸한다. 역할은 Windows 10의 오른쪽 패널(알림 센터)과 거의 같다.
- 배치의 기본 아이디어는 GNOME의 빠른 설정과 Windows 10 알림 센터를 조합한 것이다. 위쪽은 빠른 제어, 그 아래 남는 공간은 알림 목록이다.
- 사용자 말 (2026-12-20): "윈도우 10의 그 우측 패널하고 역할이 거의 비슷한 거야.", "제어 패널의 배치가 기본적으로 GNOME과 윈 10의 알림센터를 조합한 것이 기본 아이디어".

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

### D31. 패널은 데몬이 알려준 상태만 보여주고, 슬라이더는 쓰는 동안 사용자 값을 유지한다

- 결정:
  - Wi-Fi, Bluetooth, 자동 회전 토글은 누른 뒤 `Qt.binding`으로 데몬 상태 바인딩을 되살린다. 켜짐 표시는 `available && enabled`(Bluetooth는 `available && powered`).
  - 아직 구현되지 않은 Night Light, 방해 금지는 비활성(`enabled: false`)으로 둔다.
  - 장치 메뉴에서 현재 항목을 다시 골라도 체크가 풀리지 않는다.
  - 볼륨·밝기 슬라이더는 움직이는 즉시 그 값을 보여준다. 쓰기 대기 중(60ms 묶음)과 쓴 뒤 300ms 동안은 데몬 값을 무시하고, 그 뒤 데몬 값을 다시 읽는다.
  - 쓴 직후 값을 되읽지 않는다. 장치를 바꾸기 전에는 대기 중인 값을 원래 장치에 먼저 쓴다. 밝기 출력이 사라지면 대기 값은 버린다.
- 이유:
  - Checkable 버튼은 누르면 `checked`를 스스로 바꿔 바인딩이 끊긴다. 그래서 데몬이 거절해도 켜진 것처럼 보였다.
  - PulseAudio 쓰기는 비동기라 쓴 직후 `GetVolume`은 이전 값을 준다. 앞선 쓰기의 갱신 신호도 늦게 올 수 있어, 바로 받으면 슬라이더가 뒤로 튄다.
  - 기본 장치가 바뀔 때 대기 값이 새 장치로 가면 다른 장치의 음량이 바뀐다.
- 검토: 3차·4차 코드 검토 지적.
- 결정일: 2026-12-19

### D32. 사용자가 입력한 Wi-Fi 비밀번호는 비밀값 플래그에 따라 저장한다

- 결정: 연결이 활성화되면 입력한 비밀번호를 플래그에 따라 저장한다.
  - "저장 안 함"(NotSaved): 저장하지 않는다.
  - 에이전트 소유(AgentOwned, Plasma가 만든 연결): Plasma와 같은 KWallet 항목(`{uuid};설정`, JSON)에 기존 값과 합쳐 쓴다.
    - 읽기가 실패하면(항목 없음 제외) 덮어쓰지 않는다.
    - 키링을 못 쓰면 저장하지 않는다. NetworkManager로 옮겨 쓰지 않는다.
  - 시스템 소유(플래그 0): NetworkManager 연결에 저장한다. 이미 저장된 비밀값을 먼저 읽어 함께 보낸다.
- 이유:
  - plasma-nm은 에이전트 소유 비밀만 지갑에 저장한다(`kded/secretagent.cpp`).
  - 에이전트 소유 비밀을 연결에 쓰면 모든 사용자용으로 바뀐다.
  - NetworkManager `Update`는 비밀값이 하나라도 있으면 저장된 비밀값 전체를 바꾼다고 알려져 있어(검토에서 지적, NetworkManager 소스로는 미확인), 함께 보내지 않으면 다른 비밀값이 지워질 수 있다.
  - 읽기 실패 뒤 덮어쓰면 같은 항목의 802.1X 값 등이 지워진다.
- 결정일: 2026-12-19

### D33. 볼륨 장치를 고르면 시스템 기본 출력으로 바꾸고, 슬라이더는 항상 기본 출력을 따라간다 (2026-12-19 변경)

- 결정:
  - 장치를 고르면 셸이 `SetDefaultDevice`를 부르고(`shell/src/AudioControl.cpp` `select()`), 데몬이 기본 출력을 바꾼다(D41).
  - 슬라이더는 항상 사운드 서버의 기본 출력을 따라간다. 고른 장치가 기본 출력이 될 때까지(최대 3초) 고른 장치를 보여준다.
- 이유: 사용자 답 "2. 당연히 그래야지." (2026-12-19). 처음 결정(기본 장치를 바꾸지 않음)은 이 답으로 대체한다.
- 결정일: 2026-12-19

### D34. 볼륨은 가장 큰 채널 기준으로 보여주고 채널 비율을 유지해 쓴다. 0은 음소거한다

- 결정:
  - 표시값은 `pa_cvolume_max / PA_VOLUME_NORM`(100% 초과는 100%로 표시)이다.
  - 쓰기는 `pa_cvolume_scale`로 채널 비율을 유지한다. 0에서 올릴 때는 마지막으로 0이 아니던 채널 비율을 쓴다.
  - 0으로 내리면 음소거하고, 다른 값이면 음소거를 푼다.
- 이유: plasma-pa(pulseaudio-qt)와 같다. 예전 구현은 모든 채널을 같은 값으로 써서 좌우 균형이 깨졌다.
- 결정일: 2026-12-19

### D35. 밝기 0%는 백라이트 원시값 1에 대응한다

- 결정:
  - 백라이트는 [1, max] 범위를 0~100%에 대응시킨다. max가 1 이하이면 [0, max]를 쓴다. DDC는 [0, max]를 쓴다.
  - 백라이트 고르는 순서: firmware > platform > 커넥터가 켜진 raw > 나머지 raw, 같은 순위 안에서는 이름 역순.
  - DDC 쓰기는 150ms로 묶어 보낸다. 쓰기가 대기 중이거나 진행 중이면 모니터가 알려주는 이전 값을 무시한다.
- 이유:
  - powerdevil이 이렇게 한다(`knownSafeMinBrightness`, `screenbrightnessagent.cpp`, `backlighthelper_linux.cpp`).
  - 원시값 0은 일부 패널을 완전히 끈다.
  - 예전처럼 0을 1로 바꾸기만 하면 단계가 적은 패널에서 슬라이더가 0에서 튀어 오른다.
- 결정일: 2026-12-19

### D36. 새 Wi-Fi 연결의 보안 방식은 plasma-nm처럼 고른다

- 결정:
  - `findBestWirelessSecurity`로 방식을 고른다.
  - 엔터프라이즈(802.1X): 패널에서 연결을 시도하지 않고 "설정이 필요하다"는 중립 안내만 보여준다.
  - OWE: 비밀번호 없이 연결하고 자물쇠를 표시하지 않는다.
  - WEP: 키 형식(키/암호문)을 지정한다.
  - WPA2/WPA3 혼용 AP는 `wpa-psk`, WPA3 전용은 `sae`로 만든다.
  - 방식을 알 수 없는 보안 AP는 광고 플래그로 판단한다. 802.1X → 엔터프라이즈, OWE·SAE 전용 → 해당 방식, 그 밖의 WPA → PSK, WPA 없이 Privacy만 → WEP.
  - 새 네트워크 비밀번호 칸에는 NetworkManager 규칙을 적용한다. WPA-PSK는 8~63자 또는 16진수 64자, SAE는 1자 이상, WEP는 1~64자.
- 이유:
  - 예전에는 보안 AP를 모두 WPA-PSK로 만들어 OWE, WEP, 엔터프라이즈가 실패했다.
  - 혼용 AP를 `sae`로 만들면 SAE를 못 하는 드라이버에서 실패한다.
- 결정일: 2026-12-19

### D37. Wi-Fi 비밀번호 요청은 순서대로 처리하고, 멈춘 요청과 키링 작업을 정리한다

- 결정:
  - 요청 처리:
    - 요청은 큐로 하나씩 처리한다.
    - 같은 연결·설정의 새 요청이 오면 이전 요청을 `AgentCanceled`로 끝낸다.
    - NetworkManager가 사라지면 모든 요청을 끝낸다.
    - 802.1X `password-raw`는 묻지 않는다.
  - 키링 작업:
    - 키링 읽기가 15초 안에 답하지 않거나 요청이 먼저 끝나면, KWallet 백엔드일 때만 그 작업을 지운다.
    - libsecret, gnome 백엔드에서는 작업을 지우지 않고 결과만 무시한다.
- 이유:
  - NetworkManager는 자기 호출 시간이 끝나도 취소를 보내지 않아, 새 요청이 죽은 요청 뒤에서 기다렸다.
  - QtKeychain은 작업을 하나씩만 실행해서, 멈춘 작업 하나가 이후 모든 읽기와 저장을 막는다.
  - libsecret 콜백은 작업 포인터를 그대로 쥐고 있어서 지우면 데몬이 죽는다(`libsecret.cpp`).
- 결정일: 2026-12-19

### D38. Bluetooth 페어링은 PIN/패스키 입력과 서비스 허용 질문을 지원한다

- 결정:
  - 지원하는 질문:
    - PIN: 영문·숫자 1~16자, bluedevil과 같다.
    - 패스키: 0~999999.
    - "Pair with X?": 들어오는 페어링.
    - "Allow X to connect?": 신뢰하지 않은 기기의 서비스 사용. 페어링됐지만 신뢰를 끈 기기는 묻지 않고 거절한다(bluedevil과 같다).
  - 사용자가 페어링을 수락하면 기기를 신뢰 목록에 넣는다. 서비스 1회 허용은 신뢰로 바꾸지 않는다.
  - 질문이 닫히는 때:
    - 표시만 하는 코드: 페어링 상태가 바뀌거나 Pane이 시작한 페어링이 끝나면 닫는다.
    - 다른 페어링 질문: 기기가 새로 페어링되면 닫는다.
    - 서비스 질문: 답하거나 BlueZ가 취소할 때만 닫는다.
    - BlueZ가 사라지면 모든 질문을 닫는다.
  - 에이전트 등록은 `operationalChanged(true)`에서만 한다.
- 이유:
  - 예전에는 PIN/패스키 요청을 바로 거절해 옛 기기와 페어링하지 못했다.
  - 상대가 시작한 페어링은 신뢰가 없어 이후 서비스 연결이 조용히 거절됐다.
  - bluez-qt는 초기화 중에도 이 신호를 보내므로, 두 곳에서 등록하면 두 번 등록된다(`manager_p.cpp`).
- 한계: BlueZ에는 상대가 시작한 페어링을 취소하는 API가 없다(`Device1.CancelPairing`은 `Pair()`만 취소한다). 그래서 표시 코드의 Cancel은 상자만 닫는다.
- 결정일: 2026-12-19

### D39. NetworkManager·BlueZ·센서 서비스가 다시 시작돼도 따라간다

- 결정:
  - NetworkManager가 사라지면 장치와 네트워크 연결을 끊고, 다시 나타나면 장치를 다시 붙인다.
  - iio-sensor-proxy가 다시 나타나면 가속도계를 다시 요청한다.
  - BlueZ가 다시 시작되면 에이전트를 다시 등록한다(D38).
  - 데몬은 모든 객체를 등록한 뒤 D-Bus 이름을 얻는다.
- 이유: 재시작 뒤 옛 객체를 붙잡고 있으면 상태가 멈췄다. 이름을 먼저 얻으면 셸이 아직 없는 객체를 호출할 수 있다.
- 결정일: 2026-12-19

### D40. 코드 검토는 서로 다른 방향의 검토 서브에이전트 3개 이상으로 한다

- 결정: 보고 전에 서로 다른 관점(수명·동시성, 사용자 화면·KDE 동작, 프로토콜·예외 경우 등)의 검토 서브에이전트를 3개 이상 띄운다. 지적 사항을 고친 뒤 다시 검토한다.
- 이유: 사용자 지시 "무조건 코드 재검토해서 잠재적 문제 다 찾아내고 다 고치고 나서 보고해", "검토 서브에이전트 3개 이상 띄워서 전부 다른 방향성으로 검토시키라고" (2026-12-19).
- 결정일: 2026-12-19

### D41. 기본 출력 변경은 plasma-pa처럼 저장된 스트림 대상도 옮긴다

- 결정:
  - `PulseAudioClient::setDefaultSink`(`settings-daemon/src/PulseAudioClient.cpp:294`)가 `pa_context_set_default_sink`를 보낸다.
  - 이어서 `pa_ext_stream_restore_read`로 저장된 항목을 읽고, `sink-input-by` 항목의 장치를 새 기본 출력으로 바꿔 `pa_ext_stream_restore_write(PA_UPDATE_REPLACE, apply_immediately=1)`로 쓴다.
- 이유: pulseaudio-qt `Context::setDefaultSink`(plasma-pa)가 이렇게 한다. 이렇게 하지 않으면 이미 소리를 내는 프로그램은 예전 장치에 남는다.
- 결정일: 2026-12-19

### D42. 볼륨은 0~100%, 밝기는 1~100%

- 결정:
  - 볼륨 슬라이더는 0~100%(0은 음소거, D34). 100% 초과는 허용하지 않는다.
  - 밝기 슬라이더는 `minimum: 0.01`(`shell/ui/ControlPanel.qml`, `DeviceSlider.qml`의 `minimum`)부터 시작한다.
  - 데몬도 `minimumBrightness = 0.01`로 쓰기 값(`BrightnessService.cpp:204`)과 저장값 복원(`BrightnessService.cpp:127`)을 1% 아래로 내리지 않는다.
  - DDC는 1% 이상인데 원시값이 0이 되면 1로 쓴다(`DdcClient.cpp:172`).
- 이유: 사용자 답 "3. 100%까지만, 그리고 밝기는 최하 1%까지.(볼륨은 0% 가능)" (2026-12-19).
- 결정일: 2026-12-19

### D43. 배터리는 데몬이 UPower DisplayDevice로 읽는다

- 결정:
  - 데몬에 `org.pane.Settings.Battery`(`/org/pane/Settings/Battery`)를 둔다. `GetState()`는 `{present, percentage}`, 바뀌면 `StateChanged`.
  - `/org/freedesktop/UPower/devices/DisplayDevice`의 `Type`이 2(Battery)이고 `IsPresent`이면 배터리가 있다고 본다. `Percentage`를 쓴다.
  - `Type`, `IsPresent`, `Percentage`가 바뀔 때만 다시 읽고, UPower가 다시 시작되면 다시 읽는다.
  - 새 라이브러리 없이 QtDBus로 읽는다.
- 이유: 사용자 답 1번의 "배터리". UPower DisplayDevice는 여러 배터리를 합친 값이라 Plasma도 이것을 쓴다.
- 결정일: 2026-12-19

### D44. 상단 바 상태 아이콘

- 결정 (`shell/ui/TopBar.qml`):
  - 빠른 설정 버튼 안에 음소거, Bluetooth, Wi-Fi, 배터리 아이콘을 둔다.
    - 음소거(`MuteIcon.qml`): 기본 출력이 음소거일 때만 보인다.
    - Bluetooth(`BluetoothStatusIcon.qml`): 켜져 있으면 로고, 연결된 장치 수만큼 점. 로고는 점이 있든 없든 세로 가운데에 그려 다른 아이콘과 높이를 맞추고, 점은 로고 아래에 둔다(2026-12-20, 사용자 지적 "중앙정렬"). 꺼져 있거나 어댑터가 없으면 보이지 않는다(사용자가 정하지 않은 부분, 내 판단).
    - 배터리(`BatteryIcon.qml`): 테두리와 남은 양만큼 채운 칸. 배터리가 없으면 보이지 않는다.
  - 알림(`NotificationIndicator.qml`)은 빠른 설정 버튼 앞에 둔다. 알림이 없으면 빈 원, 있으면 채운 원 안에 개수(99 초과는 "99+"). 숫자는 줄 높이 전체(Label의 높이)가 아니라 글자 모양의 경계(`TextMetrics.tightBoundingRect`, 16배 크기에서 잰 값)로 원 중심에 맞춘다(2026-12-20, 사용자 지적 "알림 글자 중앙 정렬").
  - 알림 개수는 셸의 알림 서버(`NotificationServer`)가 가진 알림 수다. 상세는 [알림 서버 설계](Notifications.md).
- 이유: 사용자 답 "1. 음소거, 블루투스 연결상태(연결 없으면 그냥 블투 로고고 있으면 프로그램들처럼 연결 대수만큼 점), 배터리, 알림 표기(기본적으로 빈 원, 알림 있으면 차고 있는 만큼 숫자) 표기해" (2026-12-19).
- 결정일: 2026-12-19

### D45. 비밀번호·페어링 요청이 오면 빠른 설정 패널을 자동으로 연다

- 결정 (`shell/ui/Main.qml`):
  - Wi-Fi 비밀번호 요청이 오면 패널을 열고 Wi-Fi 페이지로, Bluetooth 페어링 요청이 오면 Bluetooth 페이지로 간다.
  - 한 종류의 질문이 화면에 떠 있는 동안 다른 종류가 오면 밀어내지 않고 기다리게 한다(`queuedRequest`). 앞의 질문이 끝나거나, 사용자가 뒤로 가기·패널 닫기로 떠나면 기다리던 질문을 띄운다.
  - 셸이 시작될 때 이미 와 있던 요청도 패널 표면 설정(`LayerSurface::configure`)이 끝난 뒤 띄운다(`ShellApplication.cpp`의 `showPendingRequest` 호출).
- 이유: 사용자 답 "4. 당연히 띄워야지" (2026-12-19). 질문을 밀어내면 앞의 질문이 사용자에게 보이지 않은 채 시간 초과된다.
- 결정일: 2026-12-19

### D46. 숨김 네트워크 연결

- 결정:
  - Wi-Fi 페이지에 "Hidden Network…" 버튼과 입력 양식(SSID, 보안 방식 psk/sae/wep/none, 비밀번호)을 둔다(`shell/ui/HiddenNetworkForm.qml`). SSID는 32바이트까지.
  - 데몬 `ConnectHidden(ssid, security, password)`(`NetworkService.cpp:530`):
    - 같은 SSID로 저장된 연결이 있으면(`NetworkManager::listConnections()`) 그 연결을 쓴다. `hidden`이 꺼져 있으면 켜서 저장한 뒤 연결한다.
    - 없으면 `hidden=true`인 새 연결을 만들고 연결한다. 숨김 네트워크는 검색 결과에 없으므로 특정 AP 없이("/") 연결한다.
  - 실패하면 양식을 닫지 않고 오류를 보여준다.
- 이유: 사용자 답 "5. 어." (2026-12-19). plasma-nm도 숨김 네트워크를 `hidden=true` 연결로 만든다.
- 결정일: 2026-12-19

### D47. 데몬이 시작할 때 `pam_kwallet_init`을 실행한다

- 결정 (`settings-daemon/src/main.cpp` `startKWallet()`):
  - `PAM_KWALLET5_LOGIN` 환경 변수가 있을 때만 실행한다(kwallet-pam이 로그인 때 지갑을 열 준비를 한 경우).
  - `/usr/libexec`, `/usr/lib/x86_64-linux-gnu/libexec`, `/usr/lib/aarch64-linux-gnu/libexec`, `/usr/lib`에서 찾는다.
  - 1초까지 끝나기를 기다리고, `org.kde.kwalletd6`가 D-Bus에 나타나기를 1초까지 기다린 뒤 다음으로 넘어간다.
  - 세션 시작 스크립트가 아니라 데몬에서 실행한다. 데몬이 키링을 처음 읽기 전에 끝나야 하기 때문이다. 기다리는 시간은 컴포지터가 데몬을 기다리는 5초 안에 들도록 정했다.
- 이유: 사용자 답 "6. ㅇㅇ" (2026-12-19). 실행하지 않으면 KWallet이 잠긴 채라 저장된 Wi-Fi 비밀번호를 읽지 못한다(D28, D29).
- 결정일: 2026-12-19

### D48. 외부에서 바뀐 내장 화면 밝기는 libudev로 감시한다

- 결정:
  - 데몬에 libudev 의존성을 추가한다(`settings-daemon/CMakeLists.txt`, 컴포지터는 이미 libudev를 쓴다).
  - `BacklightMonitor`(`settings-daemon/src/BacklightMonitor.cpp`)가 `udev_monitor_new_from_netlink(udev, "udev")`에 `backlight` 서브시스템 필터를 걸고, 소켓을 `QSocketNotifier`로 감시한다. action이 `change`이면 장치 이름(sysname)을 알린다.
  - `BrightnessService::backlightChanged`는 그 장치가 지금 쓰는 백라이트이면 sysfs 값을 다시 읽고, 마지막으로 본 값(`lastBacklight_`)과 다를 때만 `BrightnessChanged(내장 출력)`을 보낸다. 데몬이 직접 쓴 값(`SetBrightness`, 저장값 복원)은 쓴 직후 읽어 `lastBacklight_`에 넣으므로, 뒤따르는 커널 이벤트로 신호가 다시 나가지 않는다.
  - 셸은 이미 `BrightnessChanged`에서 다시 읽으므로 바꾸지 않았다.
  - 외부에서 바뀐 값도 패널에서 정한 값처럼 모니터 ID로 저장한다(`backlightChanged`의 `store_->setBrightness`). 재부팅·화면 재연결 때 그 값이 다시 적용된다. 사용자 선택 "저장한다" (2026-12-19).
- 이유:
  - 사용자 답 "7. 감시해야 하지 않아?"와 결정 카드 "libudev 추가 (powerdevil 방식)" (2026-12-19).
  - powerdevil이 같은 방식이다(`daemon/controllers/udevqtclient.cpp`, `backlightbrightness.cpp`의 `onDeviceChanged`, 같은 값이면 무시).
- 한계:
  - 커널은 sysfs `brightness`에 쓸 때와 드라이버가 알릴 때만 이벤트를 보낸다. 드라이버에 알리지 않고 펌웨어가 바꾸면 감지하지 못한다(powerdevil도 같다).
  - systemd-udevd가 돌지 않으면 이벤트가 오지 않는다.
  - 내장 화면(백라이트)만 해당한다. 외부 모니터(DDC)를 모니터 버튼이나 다른 프로그램으로 바꾼 값은 저장하지 않는다.
  - 원시값 0과 1은 둘 다 0%로 읽혀(D35) 그 사이 변화는 감지하지 못한다. 0%로 저장된 값은 복원할 때 1%로 올린다(D42).
  - 다른 프로그램이 잠깐 어둡게 한 값(유휴 시 화면 어둡게 하기 등)도 저장되므로, 그 상태에서 데몬이 끝나면 다음 시작 때 그 값이 적용된다.
  - 설정 파일 저장은 `QSaveFile`로 바꿨다(`SettingsStore::save`). 밖에서 밝기가 바뀔 때마다 저장하므로, 저장 중 전원이 꺼져도 파일이 잘린 채 남지 않게 하기 위해서다.
- 결정일: 2026-12-19

### D49. 제어 패널 아래 공간에 알림 목록을 둔다

- 결정 (`shell/ui/ControlPanel.qml`, `shell/ui/NotificationList.qml`):
  - 빠른 제어 아래 남는 공간 전체에 받은 알림 목록을 둔다. 별도 창은 만들지 않는다.
  - 최신 알림이 위. 각 항목은 앱 이름, 요약(2줄까지), 본문(4줄까지, 일반 텍스트)과 닫기(✕) 버튼. 목록 위에 제목 "Notifications"와 "Clear All"(알림이 없으면 비활성).
  - 알림이 없으면 "No notifications". 목록만 스크롤되고, 목록이 넘치면 스크롤 바를 항상 보인다(`ScrollBar.AlwaysOn`).
  - 사용자가 정하지 않은 부분(내 판단): 하나씩 닫기, "Clear All", 표시하는 줄 수.
  - 상단 바 알림 원은 개수만 보인다. 누르는 동작은 요청에 없어 넣지 않았다(빠른 설정 버튼이 패널을 연다).
  - 닫기와 "Clear All"은 알림을 지우고 앱에 `NotificationClosed(id, 2)`(사용자가 닫음)를 보낸다.
- 이유: 사용자 말 "아니 애초에 컨트롤 패널 아래에 넓은 공간 있잖아. 설마 그 태평양같이 넓은 부분을 비워두고 ... 별개 트레이로 만들려 했어?" (2026-12-20). 위 "기본 아이디어" 참고.
- 결정일: 2026-12-20

### D55. 패널·상단 바 UI 정리 (요구사항 5, 6, 7, 8, 11, 22번)

- 결정:
  - 5번: 상단 바 Apps 버튼은 글자 대신 앱 격자 아이콘(`AppsIcon.qml`, 3x3 칸을 QML로 그림)을 쓴다. 세로 모드의 창 관리 버튼("ActiveApps (N)")은 글자 대신 Compositor 아이콘(`assets/compositor-icon.svg`, `shell/ui/icons/compositor-icon.svg`는 그 파일로의 심볼릭 링크)을 쓴다. 창 개수는 작업 표시줄 앱 버튼처럼 아이콘 오른쪽 아래에 작은 숫자로 남긴다(기존 "ActiveApps (N)"의 N).
  - 6번: 빠른 설정 제목 줄 오른쪽에 톱니바퀴 아이콘 버튼(`GearIcon.qml`)을 두고, 비활성이던 "Open Settings" 버튼은 없앤다. 누르면 설정 앱 `pane-settings`를 실행하고 패널을 닫는다(`SettingsLauncher`: `PANE_SETTINGS_EXECUTABLE` → `pane-shell`과 같은 폴더의 `pane-settings` → PATH 순서, `QProcess::startDetached`).
  - 7번: 빠른 설정(밝기 슬라이더)과 알림 목록 사이에 1px 가로선(`notificationSeparator`)을 그린다.
  - 8번: 패널 레이어 표면을 오른쪽 360px에서 상단 바를 뺀 화면 전체로 넓힌다(네 변 고정, 바 쪽 여백). 패널은 오른쪽 360px에 그리고, 나머지는 투명한 `DismissArea`라 누르면 패널이 닫힌다. 패널 안의 빈 곳을 누르면 닫히지 않는다. 바깥을 누른 입력은 패널을 닫는 데 쓰이고 아래 창에는 전달되지 않는다(런처와 같다). 패널이 뜬 화면이 아닌 다른 모니터를 누르는 것은 감지하지 못한다.
  - 11번: 시계를 상단 바 가운데에 고정한다. 왼쪽(Apps, 작업 표시줄)은 시계 왼쪽까지, 오른쪽(알림, 상태 아이콘)은 오른쪽 끝. 세로 모드에서 시계를 숨기던 기존 동작은 바꾸지 않았다.
  - 22번: 시계 형식은 `yyyy-MM-dd(ddd) HH:mm`(예: 2026-12-20(Sun) 05:18). 요일 이름은 시스템 로캘을 따른다(기존 `ddd`와 같다).
  - 아이콘은 기존 상태 아이콘(D25)처럼 테마 없이 그린다. Compositor 아이콘만 저장소의 SVG를 쓴다.
- 이유: 사용자 요구 5, 6, 7, 8, 11, 22번 원문(`prompts/dev-prompt-54.md`), "아이콘 안쓴 버튼은 앞으로 없는 버튼 취급할 것"(10번). 8번은 패널이 오른쪽 360px 표면이라 바깥 입력이 셸에 오지 않아 생긴 문제였다.
- 결정일: 2026-12-20

### D50. 버튼에는 아이콘을 쓴다 (Material Symbols를 저장소에 넣는다)

- 결정: 셸과 설정 앱의 버튼은 아이콘을 쓴다. 아이콘은 Google Material Symbols(Apache License 2.0, `assets/icons/LICENSE`)의 Outlined 24px SVG를 `assets/icons/`에 복사해 두고 `assets/icons/PaneIcons.cmake`로 두 프로그램에 `qrc:/pane/icons/<이름>.svg`로 넣는다. 아이콘 테마가 없는 Pane 세션에서도 보이게 하기 위해서다. 어디서 가져올지는 사용자가 골랐다(2026-12-20, 결정 카드에서 "Material Symbols (Google)").
  - 뒤로가기 `arrow_back`, 스캔 `refresh`(스캔 중에는 그 자리에 BusyIndicator), Clear All `cleaning_services`(빗자루), 알림 닫기 `close`, 페이지 열기 `chevron_right`.
  - Wi-Fi 세기는 `signal_wifi_0_bar`, `network_wifi_1_bar`~`network_wifi_3_bar`, `signal_wifi_4_bar` 다섯 단계이고, 보안 네트워크는 그 위 오른쪽 아래에 `lock`을 겹쳐 그린다(Material Symbols에 4칸+자물쇠 아이콘이 없어서).
  - 머리줄의 뒤로가기·새로고침·Clear All은 아이콘만, 동작 버튼(연결, 취소, 삭제 등)은 아이콘과 글자를 같이 쓴다. 아이콘만 있는 버튼은 툴팁에 이름을 보인다.
- 이유: 사용자 말 "버튼 ... "Back", "Scan" 이지랄하지 말고 뒤로가기 아이콘에 새로고침 아이콘 쓰면 되잖아. 아이콘 안쓴 버튼은 앞으로 없는 버튼 취급할 것. Clear All은 빗자루 아이콘." (dev-prompt-54 10번)
- 결정일: 2026-12-20

### D51. Wi-Fi 목록은 페이지가 열려 있는 동안 10.2초마다 다시 스캔한다

- 결정: Wi-Fi 페이지(패널, 설정 앱)가 열려 있으면 10.2초마다 `RequestScan`. 데몬(`WifiScanner`)은 장치의 마지막 스캔(`LastScan`, 다른 프로그램이 한 것도 포함)이나 마지막 요청에서 10초가 안 지났으면 10초가 될 때까지 미룬다. 스캔 중 표시는 데몬이 요청한 스캔의 `LastScan`이 바뀔 때까지(30초 넘으면 포기).
- 이유: plasma-nm 애플릿과 같은 방식(애플릿이 열려 있는 동안 주기적으로 스캔, NetworkManager의 스캔 간격 제한에 맞춤). 스캔 중 표시가 없다는 10번 지적.
- 결정일: 2026-12-20

### D52. 패널 Wi-Fi 페이지의 동작

- 결정 (`shell/ui/WifiPage.qml`, `WifiPasswordBox.qml`, `WifiNetworkDetails.qml`):
  - 각 줄: 신호 세기 아이콘(보안 네트워크는 자물쇠를 겹침), 이름, 상태(연결됨/연결 중/실패 이유/저장됨), 연결 중이면 BusyIndicator.
  - 비밀번호 상자는 그 네트워크 줄 바로 아래에 열린다(목록 아래 따로 있던 것을 옮김). 보기/숨기기 버튼이 있다. 목록에 없는 네트워크(숨김)를 NetworkManager가 물으면 목록 위에 연다.
  - 연결된 네트워크를 누르면 바로 끊지 않고 상세(신호, 보안, 주파수, 속도, IPv4/IPv6)와 끊기·삭제(Forget)·편집 버튼을 연다. 저장된 다른 네트워크는 오른쪽 버튼으로 같은 상세를 연다.
  - 머리줄에 Wi-Fi 스위치가 있다.
  - 엔터프라이즈(802.1X) 네트워크는 설정 버튼으로 설정 앱의 새 연결 화면을 연다(`pane-settings --page network --new-wifi <ssid>`). 편집은 `--connection <uuid>`.
- 이유: 10번 "없는 것도 니가 찾아서 분석할 것"에 따라 찾은 문제(prompts/prompt-20261220-050728-network-settings.md)를 고친 것.
- 결정일: 2026-12-20

### D53. 설정 앱에 Network·Bluetooth·Sound·Brightness 페이지를 둔다

- 결정 (`settings-application/ui/`):
  - Network: Wi-Fi 스위치, 저장된 모든 연결(Plasma가 만든 것 포함, 연결/해제/편집), 저장 안 된 주변 Wi-Fi(추가), 숨김 네트워크 추가. 편집 화면(`ConnectionEditor.qml`)은 현재 상태, 일반, Wi-Fi, 보안(802.1X 포함), 비밀번호 보관 위치, IPv4/IPv6, 삭제.
  - Bluetooth: 전원, 어댑터 이름, 보이기, 장치별 연결/해제/페어링, 상세(주소, 종류, 이름 바꾸기, 신뢰, 차단, 삭제), 배터리. 페이지가 보이는 동안 장치를 찾는다. 페어링 질문은 패널이 받는다.
  - Sound: 출력·입력 장치마다 기본 장치 선택, 볼륨, 음소거.
  - Brightness: 모니터마다 밝기.
  - Night Light, Do Not Disturb는 데몬 기능이 아직 없어 넣지 않았다(D6).
- 이유: 1번 "당장 Quick Control에 있는 것들조차도 설정앱에 빠진게 굉장히 많음 ... 설정 앱에서 훨씬 더 상세한 설정 가능해야 함."
- 결정일: 2026-12-20

### D54. 연결 편집은 바뀐 값만 적용한다

- 결정: 설정 앱은 양식 전체를 보내고, 데몬은 `GetConnectionSettings`가 준 값과 같은 키를 건너뛴다. 그래서 양식으로 정확히 보일 수 없는 값(UTF-8이 아닌 SSID, "추측" metered 값, 다른 사용자의 권한, 파일이 아닌 CA 인증서, `phase2-autheap`, 오래된 `dns`)이 저장할 때 바뀌지 않는다. 보안 종류를 바꾸면 예전 종류의 비밀번호는 다시 보내지 않는다. 비밀번호 보관 위치만 바꾸면 저장된 비밀번호를 읽어 새 위치로 옮긴다.
- 이유: 재검토에서 찾은 문제(양식 전체를 다시 쓰면 위 값들이 망가지거나 NetworkManager가 거부함).
- 결정일: 2026-12-20

## 미결 사항

- 9번 "여전히 KDE의 어떠한 네트워크 세팅도 가져오지 않음": 원인을 실제 기기에서 확인하지 못했다(2026-12-20). 설정 앱의 Network 페이지는 NetworkManager의 모든 저장된 연결을 보여 주지만, 패널이 Plasma가 저장한 비밀번호를 쓰지 못하는 원인은 미니PC·태블릿 진단 뒤에 적는다.

## 참고 문서

- logind `SetBrightness`: https://man7.org/linux/man-pages/man5/org.freedesktop.login1.5.html
- systemd-backlight: https://man7.org/linux/man-pages/man8/systemd-backlight@.service.8.html
- NetworkManagerQt: https://api.kde.org/frameworks/networkmanager-qt/html/namespaceNetworkManager.html
- BluezQt Adapter: https://api.kde.org/frameworks/bluez-qt/html/classBluezQt_1_1Adapter.html
- ddcutil-service: https://manpages.opensuse.org/Tumbleweed/ddcutil-service/ddcutil-service.1.en.html
- QtKeychain: https://github.com/frankosterfeld/qtkeychain
- plasma-nm secret agent: https://invent.kde.org/plasma/plasma-nm/-/blob/master/kded/secretagent.cpp
- UPower Device: https://upower.freedesktop.org/docs/Device.html
- PulseAudio stream-restore: https://freedesktop.org/software/pulseaudio/doxygen/ext-stream-restore_8h.html
- kwallet-pam: https://invent.kde.org/plasma/kwallet-pam
