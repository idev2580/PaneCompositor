# settings-daemon 생명주기 (컴포지터 관리)

- 기본 동작: 컴포지터가 켜지면 settings-daemon을 함께 켜고, 컴포지터가 끝나면 함께 끝낸다.
- settings-application은 자동 관리 대상이 아니다. 사용자가 필요할 때 실행하는 일반 앱이며, daemon이 떠 있어야 동작한다.
- 구현: `SettingsDaemonProcess` (`ChildProcess`의 자식). `ShellProcess`와 같은 기동·회수 로직을 공유한다.

## 기동 순서 (`Server::run`)

1. Wayland 소켓·백엔드 시작, 환경(`WAYLAND_DISPLAY` 등) 설정.
2. D-Bus 이름 `org.pane.Compositor` 선점. (서버 초기화 단계에서 미리 완료. daemon이 접속할 대상이 먼저 있어야 한다.)
3. settings-daemon 시작.
4. pane-shell 시작.
5. pane-polkit-agent 시작 (`PolkitAgentProcess`, 바이너리 탐색은 같은 규칙, 재정의 변수
   `PANE_POLKIT_AGENT_EXECUTABLE`). 시작에 실패하면 로그만 남기고 계속 실행한다.
   자세한 내용: [설계 문서: polkit 인증 에이전트](../design/PolkitAgent.md).

## 바이너리 탐색

1. `PANE_SETTINGS_DAEMON_EXECUTABLE` 환경 변수가 비어 있지 않으면 그 경로 실행.
2. 컴포지터 실행 파일과 같은 디렉터리의 `pane-shell` 형제 바이너리 `pane-settings-daemon`이 실행 가능하면 실행.
3. 그 외에는 `PATH`에서 `pane-settings-daemon` 탐색 (`posix_spawnp`).

## 종료

- 컴포지터 종료 시 daemon에 `SIGTERM` → 최대 2초 대기 → 살아 있으면 `SIGKILL` 후 회수.
- daemon이 먼저 죽으면 `SIGCHLD`로 회수하고 로그만 남긴다. 컴포지터는 계속 동작한다.

## 환경 변수

| 변수 | 의미 |
|---|---|
| `PANE_SETTINGS_DAEMON_EXECUTABLE` | daemon 바이너리 경로 재정의 |
| `PANE_NO_SETTINGS_DAEMON=1` | daemon 자동 기동 끄기 (`true`/`yes`도 인정) |
| `PANE_POLKIT_AGENT_EXECUTABLE` | pane-polkit-agent 바이너리 경로 재정의 |

daemon 자동 기동에 실패해도(바이너리 없음 등) 컴포지터는 경고만 남기고 계속 실행된다.
