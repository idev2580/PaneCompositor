# Development Prompt 11: Qt layer-shell 지원 확인 및 셸 전환 준비

## 사용자 요청 / What to implement

Qt에 wlr-layer-shell 지원이 있는지 확인하고, 가능하면 Qt로 셸을 전환한다.

## 확인 결과

- KDE LayerShellQt는 wlr-layer-shell 클라이언트용 라이브러리다.
- anchor, exclusive zone, margin, top/overlay layer, keyboard none/on-demand를 제공하여 기존 셸 기능에 대응한다.
- 로컬 Qt6Core/Quick/WaylandClient는 6.12.0이다. 기본 CMake 경로에서 LayerShellQt 개발 패키지는 발견하지 못했다.
- 출처: https://github.com/KDE/layer-shell-qt/blob/master/README.md
- API: https://github.com/KDE/layer-shell-qt/blob/master/src/interfaces/window.h

## Plan

1. 사용자에게 Qt Quick/QML + LayerShellQt 의존성 사용과 prompts 외 파일 변경 허락을 받는다.
2. shell/CMakeLists.txt, shell/src, shell/include, shell/ui, shell/resources를 전환한다. QML 컴포넌트는 상단바/시계/런처/제어 패널로 분리한다.
3. 기존 앱 검색/실행, 상단바 공간 예약, 패널 상호 배타 표시 및 포커스 동작을 유지한다.
4. Readme.md 빌드 의존성과 실행 설명을 갱신한다. wlroots 컴포지터는 유지한다.
5. 필요한 LayerShellQt 개발 패키지를 확인하고, 설치에 권한이 필요하면 별도 승인 절차를 따른다.
6. 빌드 후 가능한 환경에서 주기적 갱신/패널 표시/숨김을 검증한다. 컴포지터의 별도 SIGSEGV가 해결되었다고 가정하지 않는다.

## 현재 상태

사용자가 qt 브랜치에서 Qt 전환을 지시하여 위 전환 파일 변경과 LayerShellQt 도입을 승인했다. 설치된 libLayerShellQtInterface6/layer-shell-qt6는 런타임이며 개발 헤더/CMake 설정을 추가 확인한다.

구현: Qt Quick Controls/QML로 UI를 분리하고 C++ ApplicationModel에서 기존 GIO 앱 검색/실행을 유지한다. GIO는 GTK와 독립된 기존 의존성이며 desktop entry 실행 규칙을 재구현하지 않는다. LayerShellQt C++ API로 QQuickWindow가 처음 표시되기 전에 역할을 설정한다.

사용자가 layer-shell-qt6-devel 설치 완료를 알렸으며 RPM으로 6.8.2 설치 확인. 전환 구현을 계속한다.

## 구현 및 검증 결과

- Qt 6 Quick Controls + LayerShellQt 전환 완료. GTK/gtkmm/Blueprint/GResource 소스와 빌드 의존성을 제거했다.
- QML Main, TopBar, ClockWidget, LauncherPanel, ControlPanel, PanelWindow로 UI를 분리했다.
- LayerSurface가 창 표시 전에 상단바 TOP/44px exclusive zone, 좌우 OVERLAY/상단 44px margin/ON_DEMAND 역할을 설정한다. 최신 LayerShellQt에서는 deprecated useLayerShell 호출이 불필요하여 사용하지 않는다.
- ApplicationModel은 기존 GIO의 desktop entry 목록/표시 정책/앱 실행을 유지하고, 대소문자 무시 검색과 아이콘/실행 오류를 QML에 노출한다. GTK UI 코드는 남아 있지 않다.
- Qt의 signals 매크로와 GIO 필드 이름 충돌은 QT_NO_KEYWORDS + Q_SIGNALS/Q_EMIT로 해결했다.
- Readme.md 의존성/컴포넌트 설명/검증 명령 갱신.
- `cmake -S compositor -B build -DCMAKE_BUILD_TYPE=Debug`, 전체 빌드 성공.
- `ctest --test-dir build/shell --output-on-failure`: 모델/UI 테스트 2개 통과. Unicode 검색, 빈 결과/잘못된 행, 실행 실패 오류, 버튼 연결, 패널 상호 배타 표시, 성공한 실행 시에만 닫기, 검색어 전달, 타이머 갱신 검증.
- `cmake --build build --target pane-shell_qmllint`: 경고 없이 통과. `git diff --check` 통과.
- 실제 headless wlroots + pixman / Qt software 렌더링으로 12초 실행. 로그에서 LayerShellQt surface 생성과 1280x44 상단바 configure 확인, 조기 종료/Qt 오류 없음. timeout으로 정상적으로 테스트를 끝냈다. 샌드박스 소켓 생성 제한 때문에 해당 런타임 검사에 승인을 받아 실행했다.
- ldd 확인: Qt6/LayerShellQt/GIO 링크, GTK/gtkmm 링크 없음.
- 실제 데스크톱의 GPU 경로 및 물리 입력 클릭은 아직 확인하지 않았다. 컴포지터 소스는 변경하지 않았고 기존 별도 compositor SIGSEGV 해결을 주장하지 않는다.
- 변경은 qt 브랜치 작업 트리에 있으며 커밋하지 않았다.
