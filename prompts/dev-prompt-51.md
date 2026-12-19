# 개발 요청 51: Pane 알림 서버 (org.freedesktop.Notifications)

## 사용자 요구 (원문)

- "1. 음소거, 블루투스 연결상태(...), 배터리, 알림 표기(기본적으로 빈 원, 알림 있으면 차고 있는 만큼 숫자) 표기해"
- 결정 카드 "알림 표시를 위해 Pane에 알림 서버를 새로 만들까요?"에서 "알림 서버 만들기"를 선택
  (카드 설명: 셸이 org.freedesktop.Notifications를 구현해 앱 알림을 받고, 상단 바에 개수를 표시).

## 구현할 것

- 셸(`pane-shell`)이 세션 버스에서 `org.freedesktop.Notifications`를 소유하고
  `/org/freedesktop/Notifications`에 Desktop Notifications Specification 1.2 인터페이스를 낸다.
- 받은 알림 수를 상단 바 `NotificationIndicator`의 `count`로 넘긴다
  (0이면 빈 원, 있으면 채운 원에 개수. 표시는 D44에서 이미 구현됨).

## 계획

1. `NotificationServer`(shell/src, shell/include/pane/shell): 명세의 메서드
   `GetCapabilities`, `Notify`, `CloseNotification`, `GetServerInformation`과
   시그널 `NotificationClosed`. QML용 `count` 속성.
2. 알림 보관 방식은 Plasma(libnotificationmanager)를 따른다:
   - 만료 시간이 지나면 `NotificationClosed(id, 1)`을 보내지만, 일반 알림은 기록에 남아 개수에 계속 포함된다.
   - `transient` 힌트가 있는 알림은 기록에 남지 않으므로 만료되면 지운다.
   - `CloseNotification`이 오면 지우고 `NotificationClosed(id, 3)`.
3. 사용자가 알림을 보거나 지우는 화면은 요청에 없어서 만들지 않는다. 결정 카드로 따로 묻는다.
4. Plasma처럼 이름을 ReplaceExistingService로 요청한다. 내주지 않는 다른 서버가 가지고 있으면 경고만 남긴다.
5. 테스트, 서브에이전트 3개 이상 검토, 미니PC 빌드와 headless 컴포지터에서 notify-send로 실제 확인.
6. 설계 기록은 `docs/design/Notifications.md`.
