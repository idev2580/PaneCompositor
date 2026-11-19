# 개발 요청 35: FavoritesView 탭 전환 TypeError + Launcher 우클릭 확인

## 사용자 요구 (원문 요약)

1. Shell Launcher에서 All apps ↔ Favorites 탭을 왔다갔다 하면
   `qrc:/qt/qml/PaneShell/ui/FavoritesView.qml:57: TypeError: undefined is not a function`
   오류가 뜬다. 고쳐라.
2. Launcher에서의 우클릭이 애초에 Context Menu로 되어있었는지도 확인해라.

## 조사 결과

- `shell/ui/FavoritesView.qml:57`:
  `onReferenceHeightChanged: cancelDrag()()` — `cancelDrag()`은 값을
  돌려주지 않는데 뒤에 `()`가 한 번 더 붙어 `undefined`를 함수처럼
  호출한다. 명백한 오타. 탭 전환 때 시계 접힘 애니메이션으로
  `referenceHeight`가 바뀌어 핸들러가 실행되고 TypeError가 난다.
  옆 줄(`onVisibleChanged`, `onPortraitChanged`)은 둘 다 정상적으로
  `cancelDrag()` 한 번만 호출한다.
- Launcher 우클릭: 이미 표준 Context Menu였다.
  `shell/ui/AppTile.qml`의 `Menu { id: favoriteMenu }` +
  `TapHandler` 우클릭 → `favoriteMenu.open()`.
  `AllAppsView`의 `AppListEntry`와 `FavoritesView`의 `FavoriteTile`은
  둘 다 `AppTile`을 확장하므로 같은 `Menu`를 쓴다. 빈 즐겨찾기 안내
  문구도 "Right-click or hold an app in All apps to add it here."라고
  적혀 있다. 이번 dev-prompt-34 작업은 작업표시줄(Taskbar) 메뉴를 이
  기존 패턴으로 바꾼 것이고, Launcher 쪽은 손댈 필요 없다.

## 구현 계획

1. `shell/ui/FavoritesView.qml:57`를 `onReferenceHeightChanged: cancelDrag()`로 수정.
2. (dev-prompt-34 후속) Taskbar `Menu`에 문서화된 `margins: -1` 지정.
   Qt 문서에 따르면 `Menu`의 기본 margins는 메뉴를 윈도우 안에 가두는데,
   44px 바 윈도우에서는 `y: 버튼 높이`가 윈도우 안으로 강제 복귀(`y == 0`)
   되어 offscreen 테스트에서 드러났다. `margins: -1`은 메뉴가 윈도우
   밖으로 나갈 수 있게 하는 문서화된 `Popup` API이며, 별도 패널 같은
   자작 구현이 아니다.
3. `ctest`로 셸 UI 테스트 전수 통과 + FavoritesView QWARN 소멸 확인.

## 라이브러리 검토

- 신규 의존성 없음. `QtQuick.Controls Menu` 기존 패턴 + 문서화된 `margins` 속성.
