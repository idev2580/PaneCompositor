# D-Bus 감시와 정지 대응

실제 태블릿 로그와 정적 분석을 비교한다. Display/Input/PowerDbus와 SleepLock의 오류 및 HUP 정리, 절대시각 변환, 처리량 제한과 재예약을 전용 헬퍼로 구현하고 회귀 테스트를 추가한다. 빌드 없이 확인하고 다른 경로는 권고만 보고한다.

## 대조 결과 및 설계

- 지정 경로가 없어 ~/Projects/PaneCompositor-logs-20261223/03-originals와 00-조사요약.md를 확인했다. 12/21 3888–3904행의 절전 전후 입력 지연과 DSI-1 커밋 실패 3건은 D-Bus 처리 정지의 직접 증거가 아니다.
- sd_bus_get_timeout(3)의 CLOCK_MONOTONIC 절대 마이크로초를 상대 밀리초로 올림한다. 무한 대기는 0, 만료는 1, 매우 긴 대기는 INT_MAX로 제한한다.
- sd_bus_process(3) 호출을 한 번에 32회로 제한하고 남은 작업은 1ms 뒤 재개한다. HUP, 오류, 감시 갱신 실패 시 원인과 경로를 기록하고 감시를 해제한다. SleepLock의 inhibitor도 해제한다.
- 기존 libsystemd와 Wayland 이벤트 루프를 유지한다. sd_bus_attach_event는 별도 sd-event 루프가 필요하다.
