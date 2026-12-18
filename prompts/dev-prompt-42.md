# 개발 요청 42: polkit 인증 창 (pane-polkit-agent)

## 사용자 요구 (원문)

- (Wi-Fi 새 연결이 관리자 인증이 필요한 polkit 동작이라 인증 창이 없어 거부된다는 설명 후)
  "인증창 기능부터 그럼 만들어야지"
- 결정 (모두 제안대로):
  1. 라이브러리: polkit-qt-1 (KDE, PolkitQt6-1). LXQt의 lxqt-policykit도 사용.
  2. 위치: 별도 프로그램 `pane-polkit-agent`. 컴포지터가 셸·데몬처럼 실행. 비밀번호는 그 프로세스 안에만 머문다.
  3. 창: layer-shell overlay 레이어, 키보드 독점(exclusive).
- 작업은 `qt` 브랜치에 직접.

## 근거 문서

- polkit-qt-1 `polkitqt1-agent-listener.h`, `polkitqt1-agent-session.h/.cpp`
  (completed 후 내부 세션이 해제되므로 그 뒤 cancel 금지, AsyncResult::setCompleted는 한 번만 유효).
- 참고 구현: polkit-kde-agent-1 `policykitlistener.cpp`(사용자 선택, 3회 재시도),
  lxqt-policykit `policykitagent.cpp`(UnixSessionSubject(getpid())로 등록).
- NetworkManager polkit 정책: `settings.modify.system`의 allow_active = auth_admin_keep.

## 구현 계획

1. `polkit-agent/` 새 하위 프로젝트 (최상위 옵션 `PANE_BUILD_POLKIT_AGENT`).
   - `AuthenticationListener`: `PolkitQt1::Agent::Listener` 상속. 요청 수명 관리, 신원 선택, 3회 재시도, 취소.
   - `AuthenticationRequest`: QML에 보이는 상태(메시지, 신원 목록, 프롬프트, 오류)와 사용자 동작.
   - `AuthenticationWindow`: QML 창을 LayerShellQt overlay + 키보드 exclusive로 설정하고 보이기/숨기기.
   - `ui/AuthenticationDialog.qml`.
2. 컴포지터
   - `PolkitAgentProcess`(ChildProcess): 셸 다음에 실행. 실패해도 컴포지터는 계속.
   - layer-shell 키보드 exclusive 지원: exclusive 레이어가 떠 있으면 다른 표면으로 키보드 초점을 옮기지 않음.
3. 문서: `docs/design/PolkitAgent.md`, Readme 빌드 의존성.

## 결과

- `polkit-agent/` 추가, 컴포지터 `PolkitAgentProcess`와 layer-shell `exclusive` 키보드 지원.
- 확인: 에이전트 빌드 경고 없음, qmllint 깨끗, 테스트 3개(요청 상태, 신원 이름, QML 창) 통과.
- 미확인: polkitd/logind가 없어 실제 인증은 못 돌림. wlroots가 없어 컴포지터 변경은 컴파일 못 함.
- 설계 문서: `docs/design/PolkitAgent.md` P1~P4.
