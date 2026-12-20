# 개발 요청 52: 제어 패널 아래 공간에 알림 목록

## 사용자 요구 (원문)

- "아니 애초에 컨트롤 패널 아래에 넓은 공간 있잖아. 설마 그 태평양같이 넓은 부분을 비워두고 병신같이 별개 트레이로 만들려 했어?"
- "컨트롤 패널이 알림센터를 겸한다는게 문서에 없니?" (확인 결과 저장소·프로젝트 문서에 없음. 이번에 기록한다.)

- "윈도우 10의 그 우측 패널하고 역할이 거의 비슷한 거야. 그걸 명시해놔. 제어 패널의 배치가 기본적으로 GNOME과 윈 10의 알림센터를 조합한 것이 기본 아이디어라고."
  → `shell/ShellConcept.md`의 Control Panel 항목과 `docs/design/ControlPanel.md` "기본 아이디어"에 적는다.

## 해석

- 제어 패널(빠른 설정 패널)이 알림 센터를 겸한다. 별도 창(트레이)을 만들지 않는다.
- 패널 첫 페이지의 제어 항목 아래 빈 공간(지금은 빈 `Item { Layout.fillHeight: true }`)에 받은 알림 목록을 둔다.
- 알림을 지우는 방법(이전 결정 카드의 질문): 목록에서 하나씩 지우기, 모두 지우기.

## 계획

1. `NotificationServer`: 앱 이름, 요약(summary), 본문(body)을 보관하고 최신 순 목록(`KeyedListModel`, 키 `id`)을 QML에 낸다.
   `dismiss(id)`, `dismissAll()`은 지우고 `NotificationClosed(id, 2)`(사용자가 닫음)를 보낸다.
   본문을 표시하므로 `GetCapabilities`에 `body`를 더한다(마크업은 알리지 않으므로 일반 텍스트로 표시).
2. `NotificationList.qml`: 제목 "Notifications", "Clear All" 버튼, 목록(앱 이름, 요약, 본문, 닫기 버튼). 알림이 없으면 "No notifications".
   목록만 스크롤된다. 제어 패널 `mainPage`의 빈 공간을 채운다.
3. 상단 바 알림 원은 표시만 한다(누르는 동작은 요청에 없어 넣지 않는다).
4. 테스트, 서브에이전트 3개 검토, 문서(ControlPanel.md 결정, Notifications.md), 미니PC 중첩 실행에서 확인.
