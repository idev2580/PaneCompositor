# 개발 요청 39: 설정 앱을 Kirigami로 전환

## 사용자 요구 (원문 요약)

- "설정앱 Kirigami로 바꿀 수 있나? 바꾼다면 의존성은 얼마나 늘어날까?" → 조사 결과 보고 후 "그러면 전환하자."
- 기준: 가장 최근 브랜치(`claude/project-thread-o5kwue`).
- 결정과 이유는 `docs/design`에 기록한다.
- `qqc2-desktop-style`은 넣지 않는다 (조사에서 필수가 아니라고 보고함).

## 근거 코드 (전환 전)

- `settings-application/CMakeLists.txt`: Qt6 Quick/QuickControls2/DBus만 사용.
- `ui/Main.qml`: `ApplicationWindow` + `isNarrow`(폭 < 720) / `detailOpen`으로 넓은·좁은 화면을 직접 전환.
- `ui/OverviewPage.qml`: 넓은 화면 `SplitView`(사이드바 160~320, 기본 220) + 상세, 좁은 화면 목록 → 상세 + `ToolBar`의 ‹ Back.
- `ui/SettingsSidebar.qml`: flat `Button` Repeater.
- `ui/ShellDetail.qml`, `ui/InputsDetail.qml`, `ui/MonitorForm.qml`: `GroupBox` + `ScrollView` + `RowLayout(Label, 컨트롤)`.
- `ui/NoDaemonPage.qml`, `OverviewPage.qml`의 `detailPlaceholder`: 안내 문구 + 버튼.
- `tests/tst_navigation.qml`: 위 구조의 objectName(`wideRow`, `narrowList`, `narrowDetail`, `backButton`)에 맞춘 테스트.

## 구현 계획

1. 빌드: `find_package(KF6Kirigami 6.16 REQUIRED)` 추가 (열 드래그 크기 조절 `ColumnView.interactiveResizeEnabled`가 6.16부터).
   Readme 빌드 요구 패키지에 `kf6-kirigami-devel` 추가.
2. 창과 화면 이동: `Kirigami.ApplicationWindow`의 `pageStack`(PageRow) 사용.
   - 0번 열: 카테고리 목록 페이지, 1번 열: 선택한 상세 페이지(선택 전에는 안내 페이지).
   - 넓은/좁은 기준 720px 유지: `pageStack.defaultColumnWidth: 360` (PageRow `wideMode` = 폭 ≥ 기본 열 폭 × 2).
   - 넓은 화면에서 목록 열은 드래그로 160~320px 조절(기본 220): `columnResizeMode`를 넓은 화면에서 `DynamicColumns`로 둔다.
   - 좁은 화면 뒤로 가기: 처음에는 Kirigami 전역 툴바의 뒤로 가기 버튼을 쓰려 했으나, 아이콘만 있는 버튼이라
     아이콘 테마가 없으면 빈칸으로 보여 글자 버튼("‹ Back", `DetailTitle.qml`)으로 바꿨다 (설계 문서 S4).
   - 좁은 화면으로 바뀌면 목록을 보여 준다 (기존 동작 유지).
   - 데몬이 없으면 안내 페이지 하나만 보여 준다 (기존 동작 유지).
3. 목록: `Kirigami.ScrollablePage` + `ListView` + `ItemDelegate`.
4. 상세: `Kirigami.ScrollablePage` + `Kirigami.FormLayout` (셸, 입력). 디스플레이는 캔버스가 있어
   `Kirigami.Page` 안에 캔버스 + 폼(`ScrollView` + `FormLayout`).
   `MonitorCanvas.qml`은 직접 그리는 부분이라 그대로 둔다.
5. 안내: `Kirigami.PlaceholderMessage` (데몬 없음 + 재시도, 카테고리 선택 전 안내).
6. 테스트: `tst_navigation.qml`을 새 구조에 맞게 다시 쓴다. 검사 항목은 기존과 같게 유지.
7. 설계 문서: `docs/design/SettingsAppKirigami.md`에 결정과 이유 기록.

## 결과

- 구현 완료. 결정과 이유는 `docs/design/SettingsAppKirigami.md` (S1~S7).
- 확인: Qt 6.12.1 + Kirigami 6.33.0(nixpkgs) 환경에서 빌드 경고 0, `ctest` 3/3 통과(내비게이션 14개 케이스).
- 미확인: openSUSE Tumbleweed 실제 세션에서의 실행 (이 환경에는 컴포지터를 띄울 수 없음).
