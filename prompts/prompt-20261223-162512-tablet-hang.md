# 태블릿 반복 정지 조사 및 수정

실제 PaneCompositorLogs와 기존 I/O Hang 분석을 대조한다. 메인 루프, GPU/DRM 출력, Xwayland, 자식 대기를 점검하고 근거 순으로 수정 및 진단 로그와 회귀 검증을 추가한다. D-Bus 감시와 타이머는 별도 담당이다. 사용자 변경을 보존하고 전체 빌드는 반드시 -j4로 수행하며 결과와 잔여 위험을 보고한다.

## 로그 대조와 구체 계획

- 실제 경로는 ../PaneCompositor-logs-20261223이다. SHA256SUMS의 15개 항목과 원본을 확인했다. 기준 커밋은 7904439다.
- 02-crashes/pane-compositor-85395.log의 #5와 wlroots-assertion.txt가 출력 bind 리스너 잔류를 가리킨다. Output::handleDestroy가 sceneOutput_을 버리면 뒤의 LayerSurface::handleOutputDestroy가 가림막을 제거할 때 새 enter가 발생할 수 있다. 출력 소멸 신호 처리 중 장면 출력을 먼저 파괴하고 포인터를 지운 뒤 서버에서 제거한다. 어떤 표면이 남았는지는 미확인이다.
- 03-originals의 12/21 3699행과 12/23 247, 476행은 DSI-1 EBUSY다. 실패 시 Wayland 타이머로 재예약하고 지연을 늘려 반복 호출을 제어한다. 성공 시 해제하고 잠금 표시 확인은 성공 경로에만 둔다. 출력 제거 시 타이머를 제거한다.
- 12/21 3888–3904행의 입력 지연은 절전 전환과 겹친다. Xft.dpi 갱신은 12/23 125–126행에서 10ms 뒤 완료됐다. 입력기 종료 대기와 XCB 동기 대기는 잠재 위험이다. 시작 전에 실행하는 PortalEnvironment와 실행 중 경로를 구분한다.
- 검증은 전체 cmake --build build -j4, CTest, 격리된 SleepResumeTest, 가능하면 프레임 실패 주입으로 진행한다. 실기에서는 가려진 창이 있을 때 출력 제거 및 절전 복귀와 DSI-1 재시도를 확인한다.

참고 문서
- https://wlroots.pages.freedesktop.org/wlroots/wlr/types/wlr_scene.h.html
- https://wlroots.pages.freedesktop.org/wlroots/wlr/types/wlr_output.h.html
- https://wayland.freedesktop.org/docs/html/apc.html
- https://git.pupes.org/jachym/dwl/commit/9b323da4672b4685d76736a44f66f35943b3a24e

## 구현 및 검증 결과

- 출력 destroy 신호 맨 앞에서 scene output을 제거한다. 프레임 실패가 계속되면 16ms에서 1초까지 재시도 간격을 늘린다. 화면을 끌 때 예약을 취소하고 출력 소멸 때 타이머를 해제한다. Xwayland 응답이 불완전하면 기존 리소스를 보호한다. XCB 연결 및 응답 대기와 입력기 종료 단계에 로그를 추가했다.
- 설계부 DbusWatchTest와 출력 복구 테스트를 CTest에 등록했다. 출력 테스트는 headless에서 첫 커밋 3회를 실패시켜 재시도와 성공을 확인하고 뒤쪽 destroy 리스너에서 scene output이 사라졌는지 검사한다.
- 모든 빌드는 cmake --build build -j4로 수행했다. 테스트 모듈의 출력 헤더 누락을 고친 뒤 통합 빌드 성공. 샌드박스에서 D-Bus 소켓 생성이 거부된 5개 테스트를 포함해 제한 밖에서 전체 60/60 통과. SleepResumeTest.py 통과. 별도 headless Xwayland 세션에서 xrdb로 Xft.dpi 96 확인.
- /dev/dri가 없어 실제 i915와 DSI-1은 검증하지 못했다. XCB 동기 대기와 입력기 교체 시 종료 대기는 남아 있다. 태블릿에서 전체 화면 레이어 뒤 창을 띄운 상태의 VT 전환과 절전 복귀, 커밋 실패 뒤 복구 로그 및 터치 반응을 확인한다.
