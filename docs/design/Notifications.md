# 설계 문서: 알림 서버 (org.freedesktop.Notifications)

- 관련 요청: `prompts/dev-prompt-51.md`
- 기준 브랜치: `qt`
- 관련 결정: `docs/design/ControlPanel.md` D44 (상단 바 알림 표시)

## 목표

- 앱이 보내는 알림(Desktop Notifications Specification 1.2)을 Pane 셸이 받는다.
- 받은 알림 수를 상단 바 알림 표시(`NotificationIndicator.qml`)에 보인다. 0이면 빈 원, 있으면 채운 원에 개수.

## 구조

```
앱 (notify-send, KNotification, libnotify ...)
  └─(세션 버스)─▶ pane-shell NotificationServer
                    org.freedesktop.Notifications, /org/freedesktop/Notifications
                    └─ count ─▶ Main.qml ─▶ TopBar.notificationCount ─▶ NotificationIndicator
```

## 결정 기록

### N1. 알림 서버는 셸 프로세스 안에 둔다

- 결정: `shell/src/NotificationServer.cpp`. `ShellApplication`이 만들고 `notifications`로 QML에 넘긴다.
- 이유: 결정 카드 "셸이 org.freedesktop.Notifications를 구현해 앱 알림을 받고, 상단 바에 개수를 표시합니다"를 사용자가 골랐다 (2026-12-19). Plasma도 셸(plasmashell)이 알림 서버다.
- 결정일: 2026-12-19

### N2. 이름 소유

- 결정: 객체를 먼저 내보낸 뒤 이름을 `ReplaceExistingService`, `DontAllowReplacement`로 요청한다. 이름을 내주지 않는 다른 서버가 이미 가지고 있으면 경고를 남기고, 개수는 0으로 남는다.
- 이유: plasmashell(libnotificationmanager `ServerPrivate::init`, 세션의 주 셸일 때)이 이렇게 한다. 셸보다 먼저 D-Bus 자동 실행으로 뜬 다른 알림 서버가 이름을 내주면 셸이 가져온다.
- 결정일: 2026-12-19

### N3. 알림 보관과 개수

- 결정:
  - 개수 = 셸이 가지고 있는 알림 수.
  - `expire_timeout`이 지나면 `NotificationClosed(id, 1)`을 보내지만, 알림은 남고 개수에 포함된다 (Plasma `AbstractNotificationsModel::onNotificationRemoved`가 만료된 알림을 기록에 남기는 것과 같음).
  - 만료 시간: `-1`이면 5000ms(Plasma 팝업 기본 시간 `PopupTimeout`), `0`이면 만료하지 않는다. `urgency`가 2(critical)면 만료하지 않는다(Plasma `Notification::Private::setUrgency`).
  - `transient` 힌트가 있는 알림은 만료되면 지운다. 명세의 "persistence를 거치지 않는다"를 따른 것이다. Plasma는 모델에 남기되 기록 화면에서 숨긴다.
  - 앱이 `CloseNotification(id)`를 보내면 지우고 `NotificationClosed(id, 3)`. 가지고 있지 않은 ID여도 Plasma(`Server::closeNotification`)처럼 `NotificationClosed(id, 3)`을 보내고 오류는 돌려주지 않는다. 명세는 빈 D-Bus 오류를 돌려주라고 하지만 Plasma를 따랐다.
  - 만료된 알림도 남아 있으므로 앱이 `CloseNotification`으로 지울 수 있다(Plasma와 같음).
  - 알림을 `replaces_id`로 바꾸면 만료 시간을 다시 건다. 이미 만료된 알림이어도 같다(Plasma `onNotificationReplaced`).
  - `replaces_id`가 가지고 있지 않은 ID면 그 ID로 새 알림을 둔다(명세: 반환값은 `replaces_id`).
  - 1000개에 이르면 오래된 절반을 지우고 `NotificationClosed(id, 1)`을 보낸다(Plasma `s_notificationsLimit`).
- `GetCapabilities`는 `persistence`만 돌려준다. 개수 말고는 보여주는 것이 없어서 body, 아이콘, actions는 알리지 않는다.
- `GetServerInformation`: `"Pane Shell"`, `"Pane"`, 셸 버전, `"1.2"`.
- 이유: 사용자 요구 "알림 있으면 차고 있는 만큼 숫자". 만료될 때 지우면 대부분 5초 안에 0으로 돌아가 개수 표시가 의미가 없다.
- 알림 팝업(내용 표시)은 만들지 않았다. 요청에 없다. 셸이 이름을 가지므로 다른 알림 프로그램의 팝업도 뜨지 않는다.
- 결정일: 2026-12-19

## 미결 사항

- 사용자가 알림을 보거나 지우는 화면 (결정 카드 대기, 2026-12-19). 이것이 없으면 스스로 알림을 닫지 않는 앱(`notify-send` 등)의 알림은 셸을 다시 시작할 때까지 개수에 남는다.

## 참고 문서

- Desktop Notifications Specification 1.2: https://specifications.freedesktop.org/notification/1.2/protocol.html
  (원문 사본: https://github.com/GNOME/libnotify/blob/master/docs/notification-spec.xml)
- Plasma 알림 서버: https://invent.kde.org/plasma/plasma-workspace/-/blob/master/libnotificationmanager/server_p.cpp, server.cpp
- Plasma 알림 보관: https://invent.kde.org/plasma/plasma-workspace/-/blob/master/libnotificationmanager/abstractnotificationsmodel.cpp
- QtDBus 객체 내보내기: https://doc.qt.io/qt-6/qdbusconnection.html#registerObject
