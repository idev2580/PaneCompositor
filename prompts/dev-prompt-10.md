# Development Prompt 10: 다시 그리기 시 셸 종료 원인 조사

## 사용자 요청 / What to implement

버튼 클릭, 시간 갱신처럼 화면이 다시 그려질 때 셸이 반복해서 종료되는 원인을 찾는다. 이번 요청은 원인 조사이며, prompts 외 파일은 사용자 허락 없이 변경하지 않는다.

## Plan

1. 셸 위젯 갱신과 컴포지터 surface commit/frame 처리 코드를 읽는다.
2. 기존 조사 기록, 실행 환경 및 확보 가능한 충돌 로그/코어를 확인한다.
3. 재현 가능하면 기존 실행 파일로 재현하여 백트레이스를 확보한다.
4. 근거가 있는 원인과 최소 수정안을 제시한다. 수정이 필요하면 대상 파일과 내용을 설명하고 허락을 받는다.
5. 외부 라이브러리가 단순화에 도움이 되는지 검토하되, 도입은 사용자에게 먼저 묻는다.

## 조사 결과

- 기존 `/tmp/core-ps`(11월 8일 17:23)에서 pane-shell이 SIGFPE로 종료되었다.
- GTK 라이브러리의 충돌 명령은 `0x7fc3d7d53477: div %rcx`, RCX=0, RAX=1000000000000이다.
- 직전 코드가 `gdk_monitor_get_refresh_rate`를 호출하고 `(1000000000000 + rate/2) / rate`를 계산한다. 0인 모니터 refresh rate에 대한 정수 나눗셈이 직접 원인이다.
- `/tmp/pane-wd.log:1043,1090`에서 실제 서버/클라이언트 프로토콜 모두 `wl_output#11.mode(1, 1280, 720, 0)` 확인. refresh=0 광고가 실제로 전달되었다.
- 현재 설치 GTK는 4.24.1이다. upstream main `gdk/wayland/gdksurface-wayland.c:331-333`에는 `monitor_refresh != 0` 검사와 60Hz 기본값이 존재한다. 로컬 충돌 지점에는 이 검사가 없다.
- 컴포지터 `createProtocolGlobals()`는 presentation-time 프로토콜을 제공하지 않는다. GTK가 프레임 콜백에서 모니터 주사율로 간격을 계산하는 경로와 일치한다.
- 코어가 현재 앱 바이너리보다 오래되어 앱 프레임 심볼은 신뢰하지 않는다. GTK 모듈은 GDB가 로드했으며 위 판단은 해당 모듈의 실제 명령/레지스터와 프로토콜 로그에 근거한다. 이번 턴에서 새 충돌을 재현하지 않았다.
- `/tmp/core-pc`, `/tmp/core-pc2`는 별도의 compositor SIGSEGV 덤프다. 현재 바이너리/모듈 불일치로 이 충돌의 원인은 확정하지 않았다. 셸 SIGFPE와 구분해야 한다.
- 권장 해결: GTK의 0 주사율 방어 수정이 포함된 버전/패치를 검증한다. 프로젝트 쪽 해결은 wlroots presentation-time API 연동 또는 정확한 출력 주사율 전달을 검토한다. 기존 기록상 무조건 60Hz custom mode는 nested backend가 거부했고 필드 직접 변경도 해결하지 못했으므로 반복하지 않는다.
- 신규 외부 라이브러리는 필요하지 않다. 기존 GTK/wlroots의 해당 경로를 바로잡는 범위다. prompts 외 파일 변경 없음.
- upstream 참고: https://github.com/GNOME/gtk/blob/main/gdk/wayland/gdksurface-wayland.c
