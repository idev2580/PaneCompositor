# 작업표시줄 앱 버튼의 입력과 포커스 (#42296, #42325)

가로 작업표시줄의 `taskbarApp-*`에 적용한다. 위·아래 배치 모두 **입력으로 선택한 창**과 **실제 키보드 포커스를 받은 창**을 구분한다. 선택 요청만으로 앱을 강조하지 않는다.

## 버튼과 메뉴

[Taskbar.qml](../../shell/ui/Taskbar.qml)은 접근성 이름에는 앱 이름만, 호버 설명에는 `앱 이름 · 창 수`를 사용한다. 400ms 뒤에도 설명은 버튼을 가리지 않아야 한다. 좁은 바에서는 화면 안쪽의 별도 표시 창을 사용한다. 설명이 뜨기 전후 모두 해당 앱이나 이웃 앱으로 이동해 처음 클릭한 버튼이 한 번 동작해야 한다.

작업표시줄 앱과 트레이의 호버 설명은 열린 패널에 따라 다음처럼 배치한다.

- 런처와 제어 패널에서는 패널 안에 미리 확보한 안내 영역을 사용한다.
- 활성 창 목록이나 공유 패널이 기본 위치를 가리면 같은 출력의 좌우 빈 공간을 먼저 찾는다. 양쪽 모두 자리가 없으면 바에서 먼 쪽 패널 가장자리에서 4px 떨어진 곳에 표시한다. 한 줄도 들어가지 않으면 패널 하단에 미리 확보한 안내 영역을 사용한다. 예를 들어 420×480 화면에서 활성 창 목록이 바를 제외한 화면 전체를 채워도 목록은 움직이지 않는다.
- 시계를 눌러 연 달력은 메뉴가 아니다. 달력 아래에 날짜나 이동 버튼과 겹치지 않는 안내 영역을 둔다. 실제 트레이 메뉴나 앱 메뉴가 열리면 설명을 숨긴다.
- 한 번에 다 들어가지 않는 문구는 여러 페이지로 나누어 차례로 보여 준다.

| 입력 | 결과 |
| --- | --- |
| 좌클릭·짧은 한 손가락 터치 | 버튼 안에서 놓을 때 기본 동작 한 번. 메뉴는 열지 않는다. |
| 우클릭·긴 터치 | 창이 없으면 고정 해제 메뉴, 하나면 창 메뉴, 여러 개면 창별 하위 메뉴를 연다. 터치는 `mousePressAndHoldInterval`에 도달하면 확정한다. 손을 떼도 추가 실행이나 창 순환은 없다. |
| 확정 전 영역 이탈·드래그 기준 거리 도달·스크롤·두 번째 접촉·입력 취소·잡 상실·대상 제거 | 대기 중인 동작과 타이머를 취소한다. 재진입이나 늦은 해제로 실행하지 않는다. |

버튼별로 터치와 마우스를 따로 판정하지 않는다. 공통 `ClickArea`가 기본 동작은 `click()`, 메뉴는 `contextRequested`로 전달한다. 같은 터치에서 합성된 마우스 입력은 무시하되 직후의 독립 마우스 입력은 보존한다. 창 제목이나 포커스만 바뀔 때는 누르던 버튼을 교체하지 않는다.

앱이 한 줄에 다 들어가지 않으면 목록 아래쪽에 가로 스크롤바 높이만큼 별도 공간을 둔다. 스크롤바가 흐려져도 이 영역은 드래그에 사용하며, 그 위의 앱 버튼은 아래쪽 가장자리까지 첫 클릭을 받는다. 목록이 넘치지 않으면 버튼이 바 높이 전체를 사용한다. 메뉴는 두 경우 모두 바 바깥쪽이 아닌 화면 안쪽으로 열린다.

## 창 선택과 실제 강조

- 창 없는 고정 앱은 한 번 실행한다. 단일 창은 필요하면 최소화를 해제하고 활성화한다. 이미 활성인 창을 최소화하지 않는다.
- 같은 앱의 창은 ID 오름차순으로 순환한다. 활성 창이나 선택 기록이 없으면 첫 창부터 시작한다. 창 2, 5, 9 중 5가 활성이라면 9 → 2 → 5 순이다. 닫힌 창은 제외한다.
- `lastTarget`은 앱별로 회신을 기다리는 요청을 기억한다. 7이 활성일 때 8, 9를 요청하고 8의 회신만 왔다면 다음은 7이다. 외부에서 대기 목록에 없는 창을 활성화하면 그 창부터 다시 순환한다.
- [Server.cpp](../../compositor/src/Server.cpp)는 seat의 `focus_change`에서 실제 `focused_surface`의 소유 창만 활성화한다. 전환이 거부되면 기존 활성 창을 유지한다. [XdgView.cpp](../../compositor/src/XdgView.cpp)는 최소화할 때 팝업부터 닫고 창을 숨긴 뒤 포커스를 해제한다. X11 입력 모델 `NONE`은 키보드를 옮기지 않고 창만 올린다.
- [WindowConnection.cpp](../../shell/src/WindowConnection.cpp)는 활성 상태를 해당 창의 `done`에서 확정한다. [WindowModel.cpp](../../shell/src/WindowModel.cpp)가 묶은 앱 중 키를 받는 창의 그룹 하나만 강조한다. 앱에 포커스가 없으면 강조도 없다. 이 회신은 창 순환을 위한 대기 목록과 별개다.

## 선별 재현

평소에는 변경한 동작에 해당하는 함수와 데이터 태그만 선택한다. 아래는 위쪽 바에서 이웃 앱을 클릭하고 아래쪽 바에서 넘치는 목록의 왼쪽 가장자리를 클릭하는 예다. 저장소 루트에서 실행한다. [셸 검사 등록 조건](../../shell/CMakeLists.txt)에 따라 컴포지터, `dbus-run-session`, Python, libei 등이 필요하다.

**버튼 호버 전수 검사는 명시적으로 요청받은 경우에만** [버튼 전수 검사 안내](ButtonCoverage.md)를 따른다. `pane-shell-ui` 전체나 필터 없는 `ctest`도 긴 검사를 실행한다.

```sh
cmake -S . -B build-input -DBUILD_TESTING=ON
cmake --build build-input -j2
ctest --test-dir build-input -N
QT_QUICK_BACKEND=software QML_DISABLE_DISK_CACHE=1 \
    ./build-input/pane-shell-ui-test -platform offscreen -input "$PWD/shell/tests/tst_shell.qml" \
    ShellInteractions::test_taskbarVisibleHintAndFirstClick:top01 \
    ShellInteractions::test_overflowTaskbar:bottom-left-immediate
ctest --test-dir build-input --no-tests=error --output-on-failure -R '^pane-taskbar-focus$'
ctest --test-dir build-input --no-tests=error --output-on-failure -R '^pane-wayland-hints$'
```

[Qt Quick 검사](../../shell/tests/tst_shell.qml)의 `test_taskbarVisibleHintAndFirstClick`은 상·하 배치에서 두 앱의 접근성 이름, 표시 창의 문구·글자 픽셀·겹침, 같은 앱과 옆 앱의 첫 클릭을 확인한다. `test_shellFirstClick`은 즉시·지연 후 가장자리를, `test_taskbarMenuInput`은 창 수별 메뉴를 검사한다. `test_taskbarTouchscreenMouseDuplicate`는 [입력 도우미](../../shell/tests/main.cpp)로 터치 뒤 합성 클릭과 독립 클릭을 구분한다.

`test_overflowTaskbar`는 폭 1000px의 상·하 바에 단일 창 앱 40개를 넣는다. 스크롤바를 끝까지 드래그하기 전후에 각 버튼의 보이는 부분을 기준으로 중앙과 네 변 안쪽 1px에서 즉시 또는 설명 표시 후 클릭한다. 일부만 보이는 버튼도 포함한다. 매번 대상 창 하나만 활성화되어야 하고, 스크롤 자체는 어떤 창도 활성화하지 않아야 한다.

`pane-taskbar-focus`는 격리된 Wayland 세션에서 클라이언트의 실제 키 수신과 화면 강조를 비교한다. [pane-wayland-hints](../../shell/tests/wayland_hints/README.md)는 앱·트레이 설명이 떠 있을 때 첫 클릭과 포커스, 표시 창의 입력 통과를 확인한다. 미등록·건너뜀은 미검증이다. 오프스크린 검사로 실제 포커스나 물리 장치의 동작을 입증할 수 없다.

## 이전 회귀 결과 (2026-12-29, 현재 빌드 결과와 구분)

- #42296 당시 합성 클릭이 터치의 선택 `[9]`를 `[9, 2]`로 바꾸던 문제를 재현했다. 수정 후 독립 클릭에서만 2가 추가됐다. 당시 CTest 68/68, 가상 Wayland 입력 29/29, 별도 키 수신 20/20이었다. 터치 16회에는 포인터 버튼 중복 자체가 없어 합성 입력 차단은 Qt Quick에서 별도로 확인했다.
- #42325에서 팝업 중 전환 두 건, 활성 창 종료, 팝업을 연 창의 최소화가 실제 키 수신과 일치하지 않았다. 마지막 조합을 추가한 검사에서 수정 전 35/39, 수정 후 39/39, 당시 전체 CTest 69/69였다. 이 결과는 headless·pixman과 가상 입력을 사용한 것이며 물리 장치 검증은 아니다.
