# 개발 요청 31: 셸 TopBar 설정 + 작업표시줄 동적 전환 + 창 액션 UI

## 사용자 요구 (원문 요약)

1. 셸 설정 추가 (설정 앱에서 변경 가능):
   - TopBar 위치: Top / Bottom.
   - 멀티모니터: 모든 모니터에 표시 / 메인 모니터에만 표시.
2. 가로/세로 화면비에 따라 작업표시줄 표시 방식이 "동적"으로 전환되도록 수정:
   - 가로로 길 때: 앱들을 아이콘으로 나열.
   - 세로(포트레이트)일 때: "ActiveApps" 버튼 + 리스트 방식.
   - 현재 버그: 세로모드로 시작해 가로로 바꿔도 버튼 방식 그대로 유지됨.
3. 버튼+리스트 방식(WindowList)에서 각 항목에 창 조작 버튼 추가:
   - ListItem마다 "Minimize, Maximize, Close, Goto Center" 액션 포함.
   - 앱 아이콘 오른쪽, 앱 이름 이전에 현재 창 상태(Minimized, Maximized, None 등) 표기.
4. 아이콘 방식(가로로 길 때)에서 아이콘 우클릭 시 컨텍스트 메뉴로
   최대화, 최소화, 닫기, 중앙으로 보내기 버튼 표시.

## 현황 조사 (구현 전 읽기 전용 확인)

- `shell/ui/TopBar.qml`: `portrait: Screen.height > Screen.width`를
  `Taskbar.portrait`에 전달. `Taskbar.qml`은 portrait이면
  `activeAppsButton`만, 아니면 가로 `ListView` 아이콘 델리게이트만 표시.
  의심 지점: `Screen` 첨부 속성이 회전/리사이즈 시 갱신되지 않거나,
  바인딩이 어딘가에서 끊김. 바 자체의 width/height 기준 판정으로
  전환하는 방안 검토 필요.
- `shell/ui/WindowList.qml`: 현재 델리게이트는 클릭 시 activate만 수행.
  창 상태/액션 UI 없음.
- `shell/src/WindowModel.cpp` / `WindowConnection.cpp`:
  foreign-toplevel state 중 ACTIVATED만 추적하고, 액션은
  activate/close만 존재. Minimize/Maximize 상태 추적과
  set_maximized/set_minimized 호출, "중앙으로 보내기" 수단 추가 필요.
  "중앙으로 보내기"는 foreign-toplevel 표준 액션이 아니므로 컴포지터
  측 지원 여부(`compositor/.../ForeignToplevel`, `View`)를 먼저 확인하고,
  없으면 컴포지터 확장(프로토콜/D-Bus) 또는 스펙 조정 필요.
- `shell/src/LayerSurface.cpp`: TopBar는 상단 앵커 + exclusiveZone 고정.
  Top/Bottom 전환 시 앵커/exclusiveZone/Tasks·Controls 마진도 함께 이동.
  LayerShellQt는 Wayland role이 표시 후 변경 불가라 창 재생성 또는
  사전 설정 전략 필요.
- 멀티모니터: 현재 TopBar 단일 윈도우. 출력별 바 생성 또는 출력 지정
  방식은 LayerShellQt + Qt QScreen 문서를 읽고 결정 (AGENTS.md 규칙상
  헤더가 아닌 공식 문서 기준).
- 설정 앱: `SettingsSidebar` sections(display/inputs) + `OverviewPage`
  로더 구조. 셸 설정은 `settings-daemon` SettingsStore 신규 `shell`
  섹션 + D-Bus 서비스 + 설정 앱 클라이언트/Detail 페이지 + 셸 측
  설정 클라이언트(QML 바인딩) plumbing 필요. 기존 Inputs 구현이
  선례.

## 구현 계획

1. 문서 읽기 (코드 작성 전, AGENTS.md 준수):
   - Qt QWindow/QScreen (멀티스크린, screen 변경 시그널).
   - LayerShellQt 공식 문서 (앵커/출력 지정, 표시 후 변경 가능 여부).
   - wlr-foreign-toplevel-management 프로토콜 문서
     (state 종류, set_maximized/set_minimized 의미).
   - KDE 배경지식 우선, GNOME 문서는 GTK/GDK 외 금지.
2. 설정 plumbing (요구 1):
   - `SettingsStore`에 `shell` 섹션(`bar_position: top|bottom`,
     `bar_monitors: all|primary`).
   - 데몬 D-Bus 서비스 + 설정 앱 `ShellDetail` + `ShellSettingsClient`
     + 사이드바/내비게이션 연결 + 셸 측 설정 구독.
   - 저장값 시작 시 적용 + 변경 시그널 실시간 반영.
3. Top/Bottom + 멀티모니터 반영 (요구 1):
   - `LayerSurface`에 위치/출력 파라미터화, Tasks/Controls 마진 연동.
   - 출력별 TopBar 인스턴스 전략 확정 후 `Main.qml`/`ShellApplication`
     수정. 파일 분할 규칙 준수 (역할별 QML/C++ 분리).
4. 동적 portrait 전환 (요구 2):
   - 원인 확정(회전 시 `Screen` 값/바인딩 실측) 후, 바 크기 기준 등
     확실한 바인딩으로 수정 + 회전 전환 회귀 테스트.
5. WindowList 액션 + 상태 표기 (요구 3):
   - `WindowConnection` state 확장(minimized/maximized 등),
     `WindowModel`에 상태 노출 + minimize/maximize/close/center 액션.
   - `WindowList` 델리게이트에 상태 라벨 + 4개 버튼.
     "Goto Center"는 컴포지터 지원 확인 후 방식 확정.
6. 아이콘 우클릭 메뉴 (요구 4):
   - `Taskbar` 아이콘 델리게이트에 우클릭 `Menu` (최대화/최소화/닫기/
     중앙으로 보내기). 단일 창은 직접, 다중 창은 창 선택 하위 흐름 결정.
7. 테스트:
   - 기존 `tst_shell.qml`, 설정 내비게이션 테스트 확장.
   - 신규 상태/액션 단위 테스트 (C++ 모델 테스트 + QML 상호작용 테스트).

## 라이브러리 검토

- 현 단계에서 신규 외부 라이브러리 불필요 판단: Qt Quick Controls(메뉴/
  버튼), LayerShellQt(바 배치), 기존 foreign-toplevel 연동으로 전부
  구현 가능. 구현 중 더 간단한 대중적 대안이 발견되면 사용 전 질문 예정.

## 구현 결과

- 4개 요구 전부 구현. 전체 ctest 21개 통과, 경고 0, qmllint 에러 0
  (settings 기존 경고 1건 유지, shell 0건).
- 기본값: 바 위치 top, 모니터 primary(기존 단일 바 동작 유지).
- 실하드웨어 확인 필요: 멀티모니터 바 배치, Top/Bottom 라이브 전환,
  최소화/최대화/중앙이동 실동작 (샌드박스 소켓 차단으로 불가).

## 변경 예정 파일 (사용자 승인 필요, prompts 외 미변경 상태)

- `shell/ui/TopBar.qml`, `shell/ui/Taskbar.qml`,
  `shell/ui/WindowList.qml`, `shell/ui/Main.qml` (+ 필요 시 신규 QML 분리).
- `shell/include/pane/shell/WindowModel.hpp`,
  `shell/src/WindowModel.cpp`,
  `shell/include/pane/shell/WindowConnection.hpp`,
  `shell/src/WindowConnection.cpp`,
  `shell/include/pane/shell/LayerSurface.hpp`,
  `shell/src/LayerSurface.cpp`,
  `shell/src/ShellApplication.cpp` (+ 셸 설정 클라이언트 신규 파일).
- `settings-daemon/.../SettingsStore.*` (+ 셸 설정 서비스 신규 파일).
- `settings-application/ui/SettingsSidebar.qml`,
  `settings-application/ui/OverviewPage.qml`,
  `settings-application/ui/Main.qml` (+ `ShellDetail.qml`,
  `ShellSettingsClient.*` 신규).
- `shell/tests/*`, `settings-application/tests/*`,
  `settings-daemon/tests/*` (테스트).
- 컴포지터 "중앙으로 보내기" 지원이 없으면
  `compositor/include/pane/*`, `compositor/src/*` 추가 협의.
