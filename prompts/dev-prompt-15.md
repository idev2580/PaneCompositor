# Development Prompt 15: ShellConcept 기반 Launcher 및 Taskbar 개편

## 사용자 요청 / What to implement

shell/ShellConcept.md를 기준으로 Launcher를 전면 개편하고 TopBar에 앱별 Taskbar를 구현한다. 앞선 요청의 앱 실행 성공 시 Launcher 자동 닫기도 유지한다.

- TopBar: Launcher 버튼, 앱별 아이콘 그룹, ControlPanel 버튼. 가로 화면에서는 Taskbar, 세로 화면에서는 ActiveApps 버튼을 눌러 전체 창 목록을 표시한다. 앱에 창이 여러 개면 선택 목록을 제공한다.
- Launcher: 전체 화면. 상단 시계, 즐겨찾기/전체 앱 탭 선택, 사용자 아이콘과 로그아웃·절전·종료 버튼. 앱 실행 성공 시 자동 닫기.
- 즐겨찾기: 동일 크기 타일, 실행 중 표시 점, 우클릭 또는 길게 누르기로 등록/해제, 재시작 후에도 저장. 가로 화면은 가로 페이지, 세로 화면은 세로 페이지. 각 페이지는 해당 방향 화면의 최대 2/3이며 다음 페이지 일부가 보이고 그 타일도 바로 클릭할 수 있다.
- 전체 앱: 알파벳 순 목록, 검색, 앱 카테고리 선택.
- ControlPanel의 신규 기능은 문서의 TODO이므로 이번 범위에서 제외한다.

## Plan

1. 사용자에게 prompts 외 변경 및 Qt 모듈 사용을 승인받는다.
2. 기존 Qt Quick Controls/Layout, GIO, LayerShellQt를 활용한다. GIO desktop entry 정보로 앱 ID와 카테고리를 읽고 QSettings로 즐겨찾기를 저장한다.
3. wlroots foreign-toplevel-management 프로토콜로 실제 창 목록·앱 ID·활성 상태를 노출하고 활성화 요청을 처리한다. 컴포지터와 셸에 각각 독립 클래스를 추가하고 View 수명 주기와 연동한다.
4. 셸은 Qt WaylandClient의 프로토콜 지원을 활용해 창 모델을 만들고 앱별 그룹과 창 선택을 구현한다. Qt DBus로 사용자 세션의 로그아웃과 logind의 절전·종료를 연결하고 실패를 UI에 표시한다. 테스트에서는 실제 세션 작업을 호출하지 않는다.
5. Launcher를 상단 영역, 즐겨찾기 페이지, 전체 앱 목록, 앱 타일 등 읽기 쉬운 QML 컴포넌트로 분리한다. 전체 화면 layer 배치와 화면 비율 변화에 대응한다.
6. 모델·QML 테스트를 요구사항에 맞게 보강하고 빌드, QML 검사, 가능한 headless 통합 검증을 수행한다.

## 예상 변경 범위 / 승인 완료

사용자가 위 구현 범위를 승인했다. 후속 지시로 GitLab 원본의 특정 커밋에 고정한 XML을 저장소에 포함한다. 빌드 시 네트워크 다운로드는 수행하지 않는다.

- shell/ui/Main.qml, TopBar.qml, LauncherPanel.qml 및 신규 Taskbar/창 목록/Launcher 하위 QML 컴포넌트
- shell/src 및 shell/include/pane/shell의 ApplicationModel, ShellApplication, LayerSurface와 신규 창 모델·세션 제어 클래스
- shell/CMakeLists.txt, shell/tests 및 필요한 프로토콜 리소스
- compositor의 Server, View, Wlroots.hpp, CMakeLists.txt와 신규 foreign-toplevel 연동 클래스

외부 라이브러리 검토: 새로운 UI 프레임워크 대신 기존 Qt/GIO/wlroots를 재사용한다. 추가 Qt 모듈은 Qt WaylandClient와 Qt DBus를 제안한다. 현재 두 모듈 모두 설치되어 있다. 사용자 승인 전에는 prompts 외 파일을 변경하지 않는다.

## 구현 결과

- Launcher를 전체 화면 layer surface로 전환하고 상단 영역, AppTile, FavoritesView, AllAppsView로 분리했다. 가로/세로 페이지, 다음 페이지 직접 클릭, 우클릭/길게 누르기, 즐겨찾기 영속 저장, 카테고리 필터와 실행 성공 시 닫기를 구현했다.
- Taskbar는 앱별 창 그룹과 활성 표시를 제공한다. 단일 창은 바로 활성화하고 다중 창은 목록에서 선택한다. 세로 화면에서는 ActiveApps 버튼으로 전체 창 목록을 연다.
- ForeignToplevel 클래스로 매핑된 창의 앱 ID·제목·상태와 활성화/닫기 요청을 연동했다. 셸 WindowConnection/WindowModel은 Qt Wayland 연결을 사용한다.
- SessionController는 Qt DBus/logind를 사용한다. 로그아웃/전원 종료 전 확인창을 표시하며, 시스템 거절·오류를 Launcher에 표시한다.
- GitLab 원본 커밋 `1106a4a1c57562ddd438c547da4c0d6dc150d624`의 프로토콜 XML을 원형 그대로 shell/protocols에 포함했다. README에 출처·체크섬·라이선스·갱신 절차를 기록했다. CMake는 로컬 XML에서 바인딩을 생성하며 다운로드하지 않는다.

## 검증

- 전체 CMake 빌드, pane-shell_qmllint, CTest 모델/UI 테스트 통과. 컴파일 및 QML 검사 경고 없음.
- UI 테스트 14건: 패널 전환, 실행 성공/실패, 검색·카테고리, 우클릭·길게 누르기, 가로/세로 다음 페이지 타일 직접 실행, 세로 Taskbar, 창 선택, 시계 등.
- 임시 `/tmp/pane-window-integration.cpp`와 headless/pixman 컴포지터에서 실제 Wayland 창 두 개로 앱별 그룹, 창 활성화, 제목 갱신, unmap 시 제거를 확인했다. 가상 화면에서 실제 셸 실행도 확인했다.
- 가로/세로 Launcher를 offscreen으로 렌더링해 배치를 확인했다.
- `git diff --check`와 vendored XML 체크섬 확인 통과.
- 실제 로그아웃·절전·종료는 실행하지 않았다. 실제 하드웨어에서의 전체 셸 사용 검증은 별도로 필요하다.
