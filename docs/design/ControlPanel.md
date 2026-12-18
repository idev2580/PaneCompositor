# 설계 문서: 셸 제어 패널 (Wi-Fi / Bluetooth / 자동회전 / 밝기 / 볼륨)

- 관련 요청: `prompts/dev-prompt-37.md`
- 기준 브랜치: `qt`
- 상태: 계획 단계. 결정이 내려질 때마다 이 문서의 "결정 기록"에 추가한다.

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

- 결정: 모니터 ID 항목(`monitors.<id>`)에 `brightness`(0.0–1.0) 키로 저장하고,
  데몬 시작·핫플러그 때 다시 적용한다.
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

## 미결 사항

- 없음 (2026-12-18 기준).

## 참고 문서

- logind `SetBrightness`: https://man7.org/linux/man-pages/man5/org.freedesktop.login1.5.html
- systemd-backlight: https://man7.org/linux/man-pages/man8/systemd-backlight@.service.8.html
- NetworkManagerQt: https://api.kde.org/frameworks/networkmanager-qt/html/namespaceNetworkManager.html
- BluezQt Adapter: https://api.kde.org/frameworks/bluez-qt/html/classBluezQt_1_1Adapter.html
- ddcutil-service: https://manpages.opensuse.org/Tumbleweed/ddcutil-service/ddcutil-service.1.en.html
