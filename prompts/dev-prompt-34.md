# 개발 요청 34: 작업표시줄 아이콘 우클릭 메뉴를 기존 Menu 구현체로 교체 + 아이콘 왼쪽 끝 정렬

## 사용자 요구 (원문 요약)

1. 현재 셸에서 작업표시줄 아이콘 우클릭할 때, 정확히 우클릭한 위치에서 메뉴가 생기는데, 그거 아이콘 왼쪽 끝으로 맞춰.
2. 그 우클릭으로 나오는 컨텍스트 메뉴, 실제 앱들 컨텍스트 메뉴랑 동일하게 화면 상에 아무데나 클릭하면 사라지는 진짜 ContextMenu로 바꿔. 애초에 왜 별도로 구현한 건지도 모르겠어. 일반적인 QT 앱들에서 사용하는 컨텍스트 메뉴 방식으로 바꿔. 괜히 병신같이 구현하지 말고.
3. 후속 정정: 네가 구현하지 말고 있는 컨텍스트 메뉴 구현체를 갖다 쓰라고.

## 해석

- 새로 만들지 말 것. 이미 저장소에 있는 컨텍스트 메뉴 구현체를 재사용할 것.
- 저장소에 있는 구현체는 `QtQuick.Controls`의 `Menu` + `MenuItem` 방식:
  - `shell/ui/AppTile.qml`의 `favoriteMenu` (`Menu` + `MenuItem`, `TapHandler` 우클릭에 `favoriteMenu.open()`)
  - `shell/ui/PowerMenu.qml`의 `powerOptions` (`Menu` + `MenuItem` + `MenuSeparator`, `onClicked: powerOptions.open()`)
- 현재 작업표시줄 우클릭 메뉴는 별도 레이어셸 패널(`shell/ui/IconMenuPanel.qml` + `Main.qml`의 `openIconMenu`/`closeIconMenu` + `BarScreens.configureMenu` + `LayerSurface.configureIconMenu`)이라서 바깥 클릭에 자동으로 안 닫히고 직접 닫기/숨기기 로직이 필요함. 이게 사용자가 지적한 "별도 구현".
- 참고: `dev-prompt-33` #4에서 44px 바 윈도우 안에 `Menu`가 잘린다고 별도 패널로 분리했던 경위가 있음. 이번 요청은 그 결정을 되돌리고 표준 `Menu`로 복귀하는 것. 잘림 문제가 재발하면 보고하고 멈춤.

## 조사 (문서 기반)

- Qt `Menu` 문서: `Menu`는 컨텍스트 메뉴 또는 팝업 메뉴로 쓰는 팝업. 위치를 명시하지 않으면 데스크탑에서 마우스 커서 위치에 뜬다. `popup()` 호출이 권장 방식.
- Qt `Popup` 문서: 기본 `closePolicy`는 `Popup.CloseOnEscape | Popup.CloseOnPressOutside`. 바깥 누름/Escape에 자동 닫힘. 별도 닫기 로직 불필요.
- Qt `Menu` 문서: 서브 메뉴는 데스크탑에서 기본 캐스케이딩. 그룹(창 여러 개) 표시는 중첩 `Menu`로 해결 가능.
- 외부 인기 라이브러리 검토: 불필요. 저장소 안에 이미 표준 `QtQuick.Controls Menu` 사용 예가 2개 있음. 새로 가져올 외부 라이브러리 없음.

## 구현 계획 (잠정, 파일 변경은 사용자 승인 후)

1. `shell/ui/Taskbar.qml` 델리게이트 `Button` 안에 `QtQuick.Controls Menu`를 둔다 (`AppTile.qml` `favoriteMenu`와 같은 위치/같은 방식). 새 파일/새 컴포넌트 만들지 않음.
2. 위치 1번 요구: 클릭점(`eventPoint.scenePosition.x`) 전달 중단. `Menu`를 버튼 기준 `x: 0, y: 버튼 높이`로 열어 아이콘 왼쪽 끝에 맞춘다. `popup(parent, x, y)` 또는 `x/y` 설정 후 `open()` 중 문서에 맞는 방식 사용.
3. 동작 2번 요구: `IconMenuPanel` 별도 윈도우 방식 폐기. 단일 창이면 액션 4개(`Minimize`/`Maximize`/`Close`/`Goto Center`)를 직접 `MenuItem`으로. 여러 창이면 창 목록을 캐스케이딩 서브 `Menu`로. 바깥 클릭 닫힘은 `Menu` 기본 `closePolicy`에 맡기고 수동 `hide()`/`destroy()` 로직 삭제.
4. 정리: `IconMenuPanel.qml`, `Main.qml`의 `iconMenu`/`openIconMenu`/`closeIconMenu`, `TopBar`/`Taskbar`의 `menuRequested`/`iconMenuRequested` 신호의 클릭점 인자, `BarScreens.configureMenu`, `LayerSurface.configureIconMenu`는 미사용이 되므로 삭제 또는 정리. 테스트(`shell/tests/tst_shell.qml`의 `test_iconMenuSingle`/`test_iconMenuGroup` 등)는 `Menu` 기준으로 갱신.
5. 가독성: 기존 `AppTile`/`PowerMenu` 패턴 그대로 복사. 새 추상화/유틸/파일 분리 없음.

## 변경 예정 파일 (사용자 승인 필요)

- `shell/ui/Taskbar.qml` (델리게이트 내 `Menu` 추가, 클릭점 신호 제거)
- `shell/ui/TopBar.qml` (신호 중계 정리)
- `shell/ui/Main.qml` (`openIconMenu`/`closeIconMenu`/`iconMenuComponent` 정리)
- `shell/ui/IconMenuPanel.qml` (삭제)
- `shell/include/pane/shell/BarScreens.hpp`, `shell/src/BarScreens.cpp` (`configureMenu` 정리)
- `shell/include/pane/shell/LayerSurface.hpp`, `shell/src/LayerSurface.cpp` (`configureIconMenu` 정리)
- `shell/tests/tst_shell.qml` (메뉴 테스트를 `Menu` 기준으로 갱신)
