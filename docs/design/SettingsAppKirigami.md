# 설계 문서: 설정 앱 Kirigami 전환

- 관련 요청: `prompts/dev-prompt-39.md`
- 기준 브랜치: `claude/project-thread-o5kwue`
- 상태: 구현 완료 (2026-12-18). 결정이 내려질 때마다 이 문서의 "결정 기록"에 추가한다.

## 목표

- 설정 앱(`settings-application/`)의 화면을 Qt Quick Controls 직접 구성에서 KDE Kirigami로 바꾼다.
- 기능과 화면 동작(넓은 화면 두 단, 좁은 화면 목록 → 상세 + 뒤로 가기, 데몬 없음 안내)은 그대로 유지한다.
- C++ D-Bus 클라이언트(`DisplaySettingsClient`, `InputSettingsClient`, `ShellSettingsClient`)는 바꾸지 않는다.

## 구조

```
Kirigami.ApplicationWindow (Main.qml)
  └─ pageStack (Kirigami PageRow)
       ├─ 0번 열: SettingsSidebar.qml   (Kirigami.ScrollablePage + ListView)
       └─ 1번 열: 선택한 카테고리 페이지
            ├─ PlaceholderPage.qml  (선택 전, Kirigami.PlaceholderMessage)
            ├─ DisplayDetail.qml    (Kirigami.Page: MonitorCanvas + MonitorForm)
            ├─ InputsDetail.qml     (Kirigami.ScrollablePage + Kirigami.FormLayout)
            └─ ShellDetail.qml      (Kirigami.ScrollablePage + Kirigami.FormLayout)
  데몬 없음: pageStack에 NoDaemonPage.qml 한 장만 (Kirigami.PlaceholderMessage + 재시도)
```

- 카테고리 선택: 1번 열을 `pageStack.replace()`로 바꾼다. 목록 열(0번)은 항상 남는다.
- 데몬 연결 상태가 바뀌면 `rebuildPages()`가 페이지를 다시 쌓는다.
- 없어진 파일: `OverviewPage.qml` (넓은/좁은 화면 전환을 직접 하던 부분. PageRow가 대신한다).
- 새 파일: `PlaceholderPage.qml`, `DetailTitle.qml`.

## 결정 기록

각 항목: 결정 / 이유 / 결정일.

### S1. 설정 앱 UI는 KDE Kirigami(KF6)를 사용한다

- 결정: `find_package(KF6Kirigami 6.16 REQUIRED)`, QML에서 `import org.kde.kirigami`.
  openSUSE 빌드 패키지 `kf6-kirigami-devel` (Readme 빌드 요구 목록에 추가).
- 이유: 사용자가 조사 결과(전환 가능, 추가 의존성은 Kirigami 자신과 Qt 모듈 몇 개)를 보고 전환을 결정했다.
  Kirigami는 다른 KF6 프레임워크를 끌고 오지 않는다. 함께 들어오는 Qt 모듈은 Svg, Concurrent(빌드),
  Qt5Compat QML imports(`qt6-qt5compat-imports`)다. Qt 버전 요구(≥ 6.10)는 이미 쓰는 NetworkManagerQt/BluezQt와 같다.
- 근거: openSUSE `kf6-kirigami.spec`(6.33.0), Kirigami `CMakeLists.txt`, `KF6KirigamiConfig.cmake.in`.
- 결정일: 2026-12-18

### S2. `qqc2-desktop-style`은 넣지 않는다

- 결정: 스타일은 지정하지 않는다 (Qt Quick Controls 기본 스타일 그대로).
- 이유: 사용자 지시. `qqc2-desktop-style`은 KDE처럼 보이게 하는 선택 사항이고, KF6 Config/IconThemes/
  ColorScheme/Sonnet 등을 더 끌고 온다.
- 결정일: 2026-12-18

### S3. 넓은/좁은 화면 기준 720px 유지

- 결정: `pageStack.defaultColumnWidth: 360`.
- 이유: PageRow의 `wideMode`는 "폭 ≥ `defaultColumnWidth` × 2 그리고 페이지 2장 이상"이다.
  기존 앱의 기준(폭 < 720이면 좁은 화면)을 그대로 맞추려면 360이다. 1번 열에는 항상 페이지
  (선택 전에는 안내 페이지)가 있어 "2장 이상" 조건은 늘 만족한다.
- 결정일: 2026-12-18

### S4. 뒤로 가기는 앱에 포함한 아이콘과 `Back` 설명을 쓴다

- 결정: `pageStack.globalToolBar.showNavigationButtons: NoNavigationButtons`로 Kirigami 내비게이션 버튼을 끄고,
  카테고리 페이지의 `titleDelegate`(`DetailTitle.qml`)에 `arrow_back.svg` 아이콘 버튼과 제목을 둔다.
  좁은 화면에서는 목록으로 돌아간다. 네트워크 연결 편집 중에는 화면 폭과 무관하게 편집기를 닫는다.
- 이유: Kirigami 뒤로 가기 버튼은 아이콘만 있는 버튼(`go-previous-symbolic`)이다. 아이콘 테마가 그
  아이콘을 주지 않으면 버튼이 빈칸으로 보인다. 테스트 환경(아이콘 테마 이름이 지정되지 않은 Qt)에서
  Adwaita 아이콘 테마를 설치해도 버튼이 빈칸으로 그려지는 것을 스크린샷으로 확인했다.
  PaneCompositor 세션은 KDE/GNOME이 아니라서 Qt 플랫폼 테마가 아이콘 테마를 정해 준다는 보장이 없다.
  기존 글자 버튼 대신 리소스의 아이콘을 사용하면 아이콘 테마에 의존하지 않는다.
- 결정일: 2026-12-18, 갱신: 2026-12-29

### S5. 넓은 화면의 목록 열은 드래그로 크기 조절 (160~320px, 기본 220px)

- 결정: 목록 페이지에 `Kirigami.ColumnView.interactiveResizeEnabled: true`, `preferredWidth: 220`,
  `minimumWidth: 160`, `maximumWidth: 320`, `fillWidth: false`. 넓은 화면에서 `pageStack.columnView.columnResizeMode`를
  `DynamicColumns`로, 좁은 화면에서 `SingleColumn`으로 둔다 (`Binding`).
- 이유: 기존 `SplitView`(160~320, 기본 220)와 같은 동작. Kirigami 문서상 `preferredWidth`는 `DynamicColumns`에서만
  쓰이고, PageRow 기본값은 넓은 화면에서 `FixedColumns`라 바꿔야 한다. `interactiveResizeEnabled`는 Kirigami 6.16부터라
  최소 버전을 6.16으로 둔다.
- 결정일: 2026-12-18

### S6. 좁은 화면으로 바뀌면 목록을 보여 준다, 데몬이 없으면 안내 페이지 한 장만

- 결정: `isNarrow`가 참이 되면 `pageStack.currentIndex = 0`. 데몬이 없으면 페이지를 모두 비우고 `NoDaemonPage`만 넣는다.
- 이유: 기존 앱 동작 유지 (`onIsNarrowChanged`에서 `detailOpen = false`, 데몬 없음 화면이 전체를 덮음).
- 결정일: 2026-12-18

### S7. 폼은 `Kirigami.FormLayout`, 모니터 배치는 별도 캔버스

- 결정: 셸·입력·모니터 설정 폼은 `Kirigami.FormLayout`(왼쪽 라벨, 오른쪽 컨트롤, 좁으면 한 줄)으로 바꾼다.
  `GroupBox` 제목은 FormLayout 구역 제목(`Kirigami.FormData.isSection`)이 된다.
  `MonitorCanvas.qml`은 모니터 사각형을 직접 그리고 아래 S8의 입력 규칙을 적용한다.
- 이유: 라벨/컨트롤 정렬을 FormLayout이 맡아 `RowLayout`·`Label` 반복이 줄어든다. 캔버스는 Kirigami에 대응하는
  컴포넌트가 없고 직접 그리는 코드라 바꿀 이유가 없다.
- 결정일: 2026-12-18

### S8. 버튼 입력과 설명 (2026-12-29)

- [공통 입력 설계](20261229-input-01-A.md)에 따라 `Pane.Input`의 `ClickArea`가 짧은 터치를 좌클릭,
  긴 터치를 우클릭으로 한 번만 처리한다. 스위치, 콤보 상자 본체, 숫자 입력의 증감 버튼은
  원래의 마우스·키보드 조작을 유지한다.
- 기존 설명은 설정 창 하단의 고정 `HintSlot`에 표시한다. 비활성 버튼도 기존 설명은 유지하지만
  동작하지 않는다. 대상이 사라지면 설명도 즉시 지운다. 설명이 없는 PIN·연결 삭제·단축키 이동
  대화상자는 별도 공간을 예약하지 않는다.
- 모니터를 짧게 누르면 선택한다. 먼저 `DragHandler`가 독점 잡을 얻으면 드래그가 끝날 때만
  위치를 저장하고, 취소되면 원래 위치로 돌아간다. 이미 우클릭이 확정된 접촉은 이후 움직여도
  모니터를 이동하거나 선택하지 않는다. 새 입력에서만 다시 드래그할 수 있다.
- 모니터 폼은 [ScrollView의 장치별 기본 동작](https://doc.qt.io/qt-6/qml-qtquick-controls-scrollview.html#touch-vs-mouse-interaction)
  대신 `ScrollBar.vertical.interactive: true`를 사용한다. 첫 터치 때 스크롤바가 좁아지면 배율 버튼의
  줄바꿈이 달라져 누르고 있는 X 좌표 버튼이 이동할 수 있다. 세로 바를 두 장치에서 모두 직접
  조작할 수 있게 해 이 재배치를 막는다. 폼 자체도 터치로 스크롤할 수 있다.

## 확인

저장소 루트에서 설정 앱과 가짜 서비스 기반 Qt Quick 검사를 실행한다. 등록된
`pane-settings-navigation`은 각 콤보 선택지의 중앙·네 가장자리에서 즉시 또는 설명 지연 후
첫 클릭까지 검사한다. 등록 제한은 3600초다. `-V` 출력에서 `Test timeout computed to be: 3600`과
Qt Test의 `Totals`를 확인할 수 있다. 실제 Wayland 세션의 입력 확인은 별도다.

```sh
mkdir -p "$HOME/.cache"
export TMPDIR="$(mktemp -d "$HOME/.cache/pane-settings-check.XXXXXX")"
cmake -S settings-application -B "$TMPDIR/build" -G Ninja -DBUILD_TESTING=ON -DCMAKE_CXX_FLAGS=-g0
cmake --build "$TMPDIR/build" -j1 --target pane-settings pane-settings-navigation-test
ctest --test-dir "$TMPDIR/build" -j1 -V --output-on-failure --no-tests=error -R '^pane-settings-navigation$'
```

모니터 입력·스크롤·좁은 대화상자·설명 숨김을 빠르게 확인하려면 같은 빌드에서 다음을 실행한다.
이 명령은 전체 등록 검사를 대체하지 않는다.

```sh
QT_QUICK_BACKEND=software "$TMPDIR/build/pane-settings-navigation-test" -platform offscreen \
  SettingsNavigation::test_monitorInput SettingsNavigation::test_tap:display/xSpin.up \
  SettingsNavigation::test_positionTap SettingsNavigation::test_monitorScroll \
  SettingsNavigation::test_monitorDrag SettingsNavigation::test_narrowDialog SettingsNavigation::test_hideHint
```

`test_monitorInput`은 창 활성화만으로 키를 보내지 않는다. `activeFocusItem`이 배율 편집기로
바뀐 뒤 `activeFocus`를 확인하고 Ctrl+A, 125, Return으로 값을 검증한다. `test_positionTap`은
X 증가 버튼의 중앙과 네 가장자리를 누른 채 한 프레임을 렌더링하고, 버튼이 이동하지 않았는지와
같은 창 좌표에서 뗐을 때 변경이 한 번만 발생하는지 검사한다.

### 수정 후 고정본 r4 (2026-12-29)

Qt 6.12.1 소프트웨어 렌더링에서 등록된 `pane-settings-navigation` 전체를 분할 없이 실행했다.
3600초 제한에서 **1839.28초**(약 30분 39초, 빌드 제외)에 종료 코드 0으로 끝났다.
Qt Test 2588건 모두 통과했고 실패·건너뜀은 없었다. 기존 포커스·X 증가 탭 검사와
고정 좌표 5개, 마우스 휠·폼 터치·마우스 및 터치 스크롤바 드래그 4개를 포함한다.
실행 전후 소스 118개·상대 링크 8개·빌드 파일 301개의 지문이 일치했다.
소스 목록 SHA-256은 `20315a5097cda3356b8891aa839e30b6aceb25ad6301dfeec808c7fdf9b5cc84`다.

### 수정 전 고정본 r3 (2026-12-29)

Qt 6.12.1 소프트웨어 렌더링으로 1872.39초(빌드 제외)에 2577건 통과, 2건 실패, 건너뜀 0건이었다.
실패한 항목은 `test_monitorInput`의 배율 편집기 포커스와 `test_tap(display/xSpin.up)`의 X 좌표 증가 버튼 터치였다.

### 초기 전환 당시 결과 (2026-12-18)

- 빌드: Qt 6.12.1 + Kirigami 6.33.0 (nixpkgs) 환경, 경고 0.
- 테스트: `ctest` 3/3 통과. `tst_navigation.qml` 14개 케이스(넓은 화면 선택 3종, 목록 열 폭,
  좁은 화면 목록 → 상세 → 뒤로 3종, 좁아질 때 목록, 넓어질 때 두 단, 데몬 없음 + 재시도, 터치 이름 중복).
- 실행 중 Kirigami 내부 경고 "Created graphical object was not placed in the graphics scene"가 나온다.
  PageRow가 페이지를 비시각 객체(`pagesLogic`)를 부모로 만든 뒤 열에 넣기 때문이며(`PageRow.qml` `initPage`), 동작에는 영향이 없다.

## 참고 문서

- Kirigami ApplicationWindow / PageRow / ColumnView: https://api.kde.org/frameworks/kirigami/html/classPageRow.html ,
  https://api.kde.org/frameworks/kirigami/html/classColumnView.html (속성 설명은 6.33.0 소스의 문서 주석 `src/layouts/columnview.h`, `src/controls/PageRow.qml`로 확인)
- Kirigami FormLayout: 6.33.0 `src/layouts/FormLayout.qml` 문서 주석
- Kirigami ScrollablePage / PlaceholderMessage: 6.33.0 `src/controls/ScrollablePage.qml`, `PlaceholderMessage.qml` 문서 주석
- openSUSE 패키지: https://src.opensuse.org/pool/kf6-kirigami/raw/branch/factory/kf6-kirigami.spec
