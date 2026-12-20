# Development Prompt 18: Launcher 종료 애니메이션·상단 배치와 신규 창 중앙 배치

## 사용자 요청 / What to implement

- Launcher 닫기에도 좌상단으로 수축하는 역방향 애니메이션을 적용한다.
- 열기·닫기 속도를 기존 대비 약 1.3배 높인다 (260ms → 200ms).
- 최신 shell/ShellConcept.md에 따라 첫 행은 시계와 사용자/전원 영역, 다음 행은 탭 선택으로 구성한다.
- 탭은 화면 중앙에 텍스트에 필요한 폭의 Chip으로 표시한다. 비선택 상태도 배경과 구분하고 선택 상태는 더 밝게 표시한다.
- 새 앱 창은 화면 중앙에 켠다. TopBar와 겹치지 않도록 해당 출력의 예약 영역을 제외한 중앙을 사용하고 창 geometry 오프셋을 반영한다.

## Plan

1. 기존 승인된 셸·컴포지터·테스트 변경 범위에서 기존 Qt Quick 애니메이션/Controls와 wlroots 출력·장면 API를 재사용한다. 추가 외부 라이브러리는 필요하지 않다.
2. Launcher 요청 상태와 실제 창 표시 상태를 분리해 종료 애니메이션 완료 뒤 숨긴다. 배경/실행/탭 전환/ESC 경로를 연결하고 도중 재열기도 자연스럽게 처리한다.
3. 별도 LauncherTabs 컴포넌트에 중앙 정렬 Chip을 구성하고 LauncherHeader를 두 행으로 재배치한다.
4. Server에서 출력의 mapped exclusive layer 예약 영역을 반영한 배치 영역을 구한다. View map 시 해당 영역에 새 창을 중앙 배치하며 큰 창도 위쪽 예약 영역 위로 올라가지 않게 한다.
5. 모델/UI 테스트와 headless 창 위치 검증, 빌드·QML 검사·diff 검사를 수행한다.

## 구현 및 검증 결과

- Launcher의 requestedOpen과 물리적 visible 상태를 분리했다. 배경·앱 실행·다른 패널 전환·ESC가 dismiss 경로를 사용하며 닫기 애니메이션 완료 후 숨긴다. 닫는 도중 재열기는 현재 progress에서 반전한다.
- 열기/닫기 기본 시간은 200ms이다. 부분 진행에서 방향을 바꿀 때 남은 거리에 비례해 시간을 조정한다.
- LauncherHeader는 시계 및 사용자/전원 도구 행, 중앙 LauncherTabs 행으로 구성했다. LauncherTabs는 텍스트 폭 기반 Chip이며 비선택/선택 배경색을 구분한다.
- Server.placementArea는 중앙 출력의 mapped exclusive layer 예약 영역을 제외한다. View map 시 window geometry 오프셋을 반영해 중앙 배치하고 큰 창은 예약 영역 아래에 정렬한다. 사용자가 이동한 창은 이후 commit에서 재배치하지 않는다.
- 전체 빌드, 경고 없는 QML 검사, CTest 모델/UI 테스트, git diff --check 통과.
- UI 테스트 27건은 기존 기능과 종료 애니메이션·200ms 설정·진행 중 반전·가로/세로 상단 도구 및 중앙 Chip 배치를 포함한다.
- 임시 /tmp/pane18-placement-test.cpp로 실제 Wayland 창 두 개의 map 위치를 검증했다. 44px TopBar 예약 영역과 (300,200)의 출력 원점에서도 중앙 배치를 확인했다. 소켓 생성 제한 때문에 사용자 승인 후 샌드박스 밖에서 실행했다.
- offscreen 렌더링으로 가로·세로 배치와 종료 애니메이션 중간 프레임을 확인했다.
