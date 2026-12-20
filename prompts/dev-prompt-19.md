# 개발 요청 19: 창 최대화와 Launcher All Apps 시계 UX

## 구현할 내용

1. Compositor에서 최대화 시 Qt 앱의 크기가 그대로이거나 Electron/Chromium 앱이 축소되는 문제를 수정한다. 출력의 논리 크기와 패널이 예약한 작업 영역을 이용해 최대화 크기와 위치를 전달하고, 최대화 해제 시 기존 크기와 위치를 복원한다.
2. Shell Launcher에서 All Apps 탭으로 전환하면 시계를 축소하고 확보한 세로 공간을 앱 목록에 할당한다. Favorites로 돌아오면 다시 확대한다. 축소·확대 및 그에 따른 레이아웃 변화는 양방향 애니메이션으로 처리한다.

## 확인한 원인

- View::handleRequestMaximize는 최대화 상태만 전송하고 크기와 위치를 설정하지 않는다. 초기 configure에서도 크기는 0×0이다.
- LauncherClock의 compact는 화면 너비에만 연결되어 탭 전환에 반응하지 않으며, 글자 크기에 애니메이션이 없다.
- LayerSurface::configure에서 계산하는 usableArea가 각 호출의 지역 변수라 일반 창의 최대화 영역으로 공유되지 않는다.

## 구현 계획

1. prompts 외 파일 변경에 대한 사용자 허용을 먼저 받는다.
2. 기존 wlroots 출력·레이어 배치 코드를 활용하여 현재 창이 속한 출력의 논리 작업 영역을 구하고, 최대화 configure에 크기와 상태를 함께 반영한다. 초기 최대화 요청, 복원, 클라이언트 geometry 오프셋 및 출력 크기 변화도 고려한다.
3. 기존 전체 화면 경로와의 상태 충돌을 점검하고 필요한 범위에서 공통 배치 처리를 정리한다.
4. LauncherHeader에서 탭 상태를 LauncherClock에 전달한다. 연속적인 애니메이션 진행값으로 글자 크기와 실제 레이아웃 높이가 함께 변하게 하여 목록이 확보한 공간을 사용하도록 한다.
5. 기존 QML 테스트에 양방향 중간 프레임, 최종 크기 및 목록 높이 검증을 추가한다. 빌드와 기존 테스트를 실행하고 가능하면 headless Wayland 클라이언트로 최대화 configure와 복원을 검증한다.

## 예상 변경 범위

- compositor/include/pane/{View,Server,LayerSurface,Output}.hpp 및 대응 src/*.cpp 중 배치 변경에 필요한 파일
- shell/ui/LauncherClock.qml, shell/ui/LauncherHeader.qml
- shell/tests/tst_shell.qml
- 필요 시 최대화 검증용 compositor/tests 파일 및 compositor/CMakeLists.txt
- 빌드·테스트 실행으로 생성 또는 갱신되는 build 하위 산출물

## 라이브러리 검토

이미 사용하는 wlroots의 XDG configure/출력 배치 API와 Qt Quick의 Behavior/NumberAnimation으로 구현할 수 있다. 추가 외부 라이브러리는 현재 문제의 상태·배치 정책 구현을 대체하지 못해 도입하지 않는 방향을 제안한다.

## 진행 상태

사용자가 구현과 관련 파일 수정을 허용했다. 최대화 시 TopBar 아래에 창이 가려지지 않도록 예약 영역을 반드시 제외하라는 추가 요구를 반영했다.

- 기존 placementArea의 출력별 exclusive zone 계산을 최대화에 사용한다. TopBar 높이를 하드코딩하지 않는다.
- XDG scene helper가 geometry 오프셋을 이미 처리하므로 최대화 위치에는 작업 영역 좌표를 그대로 사용한다.
- 실제 Shell을 실행한 headless Wayland 검증에서 1280×720 출력과 44px TopBar에 대해 최대화 1280×676, 전체 화면 1280×720, 전체 화면 해제 1280×676, 최대화 해제 640×400을 확인했다. 초기 최대화 요청도 통과했다.
- QML 테스트는 가로·세로 화면에서 축소/확대 중간 프레임, 헤더 높이 복원 및 목록 높이 증가를 검증한다.
- 추가 의존성은 도입하지 않았다.
