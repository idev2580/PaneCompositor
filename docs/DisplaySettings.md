# 화면 설정 API 일람

화면(Display) 제어에 관한 전체 API 목록이다. 각 항목의 상세 설명은 링크된 문서에 분리되어 있다.

상태: 전부 구현 완료. 단위 테스트 6개 통과 + headless 종단 검증(적용·저장·재시작 복원·에러 경로·daemon 회수·앱 기동) 통과.

## D-Bus 인터페이스

| 제공자 | 서비스 | 오브젝트 경로 | 인터페이스 | 상세 |
|---|---|---|---|---|
| 컴포지터 | `org.pane.Compositor` | `/org/pane/Compositor/Display` | `org.pane.Compositor.Display` | [상세](display/CompositorDisplayDbus.md) |
| settings-daemon | `org.pane.Settings` | `/org/pane/Settings/Display` | `org.pane.Settings.Display` | [상세](display/SettingsDisplayDbus.md) |

둘 다 세션 버스 사용. 메서드 구성은 동일하고, daemon은 저장·자동회전을 덧붙인다.

### 메서드 요약 (공통)

| 메서드 | 방향 요약 |
|---|---|
| `GetOutputs() → as` | 출력 이름 목록 |
| `GetOutput(name) → a{sv}` | 출력 현재 상태 (daemon은 `auto_rotate` 포함) |
| `GetModes(name) → aa{sv}` | 지원 모드 목록 |
| `ApplyOutput(name, config) → b` | 출력 설정 적용 |
| `SetPrimary(name) → b` | 메인 화면 지정 (`""`는 해제) |
| `GetPrimary() → s` | 메인 화면 조회 |
| `GetXwaylandScaleApps() → b` | X11 앱 키우기 설정 조회 (기본 `false`) |
| `SetXwaylandScaleApps(b) → b` | X11 앱 키우기 설정 (daemon은 저장도 함) |

### 시그널 요약 (공통)

| 시그널 | 발생 시점 |
|---|---|
| `OutputsChanged()` | 출력 추가/제거 |
| `OutputChanged(name)` | 설정 적용, primary 변경 |
| `XwaylandScaleAppsChanged()` | X11 앱 키우기 설정 변경 |

## 컴포지터 C++ 출력 제어 API

| API | 역할 | 상세 |
|---|---|---|
| `DisplayMode` / `DisplayInfo` / `DisplayConfig` | 모드·상태·부분변경 구조체 | [상세](display/OutputControlApi.md) |
| `Output::modes/info/apply` | 단일 출력 조회·적용 | [상세](display/OutputControlApi.md) |
| `Server::outputNames/findOutput/applyOutput` | 출력 목록·적용 진입점 | [상세](display/OutputControlApi.md) |
| `Server::primaryOutputName/setPrimaryOutput` | 메인 화면 추적 | [상세](display/OutputControlApi.md) |

## 저장 형식·센서·프로세스

| 항목 | 내용 | 상세 |
|---|---|---|
| 설정 파일 | `~/.config/pane/display-settings.json` 스키마 | [상세](display/StorageFormat.md) |
| 자동회전 | iio-sensor-proxy 방향 → transform 매핑 | [상세](display/AutoRotate.md) |
| 생명주기 | daemon 자동 기동/종료, 환경 변수 | [상세](display/ProcessLifecycle.md) |

## 데이터 흐름

`settings-application →(D-Bus)→ settings-daemon →(저장)→ JSON →(D-Bus)→ 컴포지터 → wlroots 적용`
