# 개발 요청 27: 화면 제어 settings-application + settings-daemon (D-Bus)

## 구현할 내용

- 화면(Display) 제어 설정만 범위로 settings-application과 settings-daemon을 신규 구현한다.
- 화면 제어 패널 설정 항목:
  1. 멀티모니터: 메인(Primary) 화면 지정, 각 모니터의 상대 위치 배치
  2. 모니터별: 해상도(mode), 방향(transform/rotation), 주사율(refresh rate), 배율(scale), 자동회전 여부
- 데이터 흐름:
  - settings-application이 값을 변경하면 D-Bus로 settings-daemon에 전달
  - settings-daemon이 값을 저장(영속화)하고, 저장된 값에 따라 D-Bus로 compositor에 적용 요청
  - 자동회전 ON인 모니터는 daemon이 기울기 센서를 읽어 방향 변경을 compositor에 전송
- compositor가 켜질 때 기본적으로 settings-daemon을 함께 켠다.
- compositor가 종료되면 함께 켠 프로세스들도 같이 종료한다.
- 모든 프로세스 간 통신은 D-Bus로 한다.

## 확인한 현황

- `settings-application/`, `settings-daemon/` 디렉토리는 존재하나 비어 있다.
- compositor는 `Server` + `ShellProcess`(pane-shell 자동 시작/종료) 패턴을 이미 가지고 있다.
- `Output`은 현재 preferred mode + auto layout만 하며, mode/refresh/scale/transform/위치/primary를 외부에서 지정하는 API가 없다.
- Shell은 Qt 6 Quick + LayerShellQt 기반이며, compositor는 wlroots C++로 D-Bus 의존성이 아직 없다.
- Readme의 책임 분리: settings-application=정책 변경 도구, settings-daemon=정책 제공자, compositor=실행자.

## 구현 계획

1. D-Bus 인터페이스 정의 (예: `org.pane.Settings.Display`, `org.pane.Compositor.Display`):
   - 모니터 목록/속성 조회, 모니터별 설정 적용, 멀티모니터 배치/primary 적용, 자동회전 상태 전달.
2. compositor 측:
   - `Output`/`Server`에 출력 제어 API 추가: mode(해상도), refresh, scale, transform, layout 좌표, primary 개념.
   - D-Bus 어댑터 클래스를 별도 파일로 추가하고 Server의 public operation만 호출하도록 분리.
   - `ShellProcess` 패턴을 일반화/복제해 settings-daemon 자동 시작/종료 (`PANE_SETTINGS_DAEMON_EXECUTABLE` 오버라이드 포함).
   - compositor 종료 시 자식 프로세스 정리 순서 보장.
3. settings-daemon:
   - D-Bus 서비스 + 설정 영속화(파일 저장) + compositor D-Bus 클라이언트.
   - 자동회전: 기울기 센서 읽기 후 해당 모니터 transform 변경 요청 전송.
   - 파일 분리: DbusService / SettingsStore / CompositorClient / SensorMonitor 등으로 분리.
4. settings-application:
   - 화면 제어 패널 UI: 모니터 배치 캔버스(드래그 배치 + primary 지정), 모니터별 해상도/방향/주사율/배율/자동회전 컨트롤.
   - D-Bus 클라이언트로만 daemon과 통신 (직접 저장/직접 compositor 호출 금지).
5. 빌드/실행:
   - 루트 `CMakeLists.txt`에 `settings-daemon`, `settings-application` 서브디렉토리 추가 및 옵션화.
   - headless/nested 실행과 기존 테스트 회귀 확인.

## 라이브러리 검토

- D-Bus C++ 바인딩 후보: `sdbus-c++` (compositor/daemon용, 모던 C++ D-Bus 표준), 또는 glib `GDBus`/`GIO`.
- 센서 후보: `iio-sensor-proxy`의 D-Bus(`net.hadess.SensorProxy`)를 그대로 사용해 sysfs 직접 파싱을 피하는 방안.
- settings-application UI 후보: 기존 Shell과 일관된 Qt 6 Quick(+QtDBus) vs GNOME 스타일 GTK4+libadwaita.
- AGENTS.md 규칙에 따라 아래 질문으로 사용자 선택을 받은 뒤 착수한다.

## 결정 사항 (사용자 확정)

- 파일 변경: 전체 허용 (compositor + settings-daemon + settings-application + 루트 CMake).
- settings-application UI: Qt 6 Quick 유지 (+ QtDBus).
- D-Bus: 당초 sdbus-c++였으나 환경에 미설치 + 설치/다운로드 불가 → compositor는 sd-bus 직접 사용(wl_event_loop fd 통합), daemon/app은 QtDBus로 확정.
- 센서: iio-sensor-proxy D-Bus(`net.hadess.SensorProxy`) 사용.
- 자동 시작/종료: compositor가 settings-daemon만 자식으로 관리. settings-application은 수동 실행 일반 앱.
- 저장 형식: JSON (위치: `~/.config/pane/` 계열).
- daemon JSON/경로 처리: 새 외부 라이브러리 없이 이미 의존 중인 Qt6Core(QJsonDocument/QStandardPaths) 사용.

## 구현 및 검증 결과

- compositor: `DisplayConfig`(구조체), `Output::modes/info/apply`, `Server` 출력 조회·적용·primary API, sd-bus `DisplayDbus` 어댑터(wl_event_loop fd+타이머 통합, 싱글스레드), `ChildProcess` 일반화 + `ShellProcess`/`SettingsDaemonProcess` 분리. 버스가 없으면 D-Bus 없이 계속 동작.
- 구현 중 발견: sd-bus vtable의 signal 항목에 `SD_BUS_VTABLE_UNPRIVILEGED`를 쓰면 등록이 `-EINVAL`로 실패한다. signal은 플래그 0으로 등록해야 한다.
- settings-daemon(QtDBus): `DisplayService`(저장 후 전달, auto_rotate 소비), `SettingsStore`(JSON), `CompositorClient`, `SensorMonitor`(iio-sensor-proxy), 시작·핫플러그 적용. `org.pane.Settings` 소유.
- settings-application(Qt Quick): `DisplaySettingsClient` + QML 4종(Main/DisplayPanel/MonitorCanvas/MonitorForm). 배치 드래그, 모니터별 해상도/주사율/방향/배율/위치/자동회전/primary.
- 빌드: 루트 CMake에 옵션 2종(`PANE_BUILD_SETTINGS_DAEMON/APPLICATION`) 추가. 경고 0.
- 테스트: 기존 3개 + 신규 3개(store roundtrip·센서 매핑·client 무-daemon 내성) 전부 통과. qmllint 통과(context property unqualified 경고만).
- headless 종단 검증(격리 버스+격리 HOME, 샌드박스 해제로 소켓 허용): daemon 자동기동, scale 적용·primary 지정·위치 이동, JSON 저장, 재시작 후 저장값 자동 적용, UnknownOutput/InvalidArgs 에러 경로, SIGTERM 시 daemon 회수, pane-settings offscreen 무에러 기동까지 전부 확인.
- 문서: `docs/DisplaySettings.md` + `docs/display/` 6종을 구현과 대조 완료. 저장 경로는 `$XDG_CONFIG_HOME` 우선임을 명시.
