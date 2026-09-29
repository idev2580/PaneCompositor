# Development Prompt 5: 좁은 TopBar + "Primary buffer size mismatch" 수정

## User report (ko)

- `Primary buffer size mismatch`만 반복 (우리의 `Failed to render output`은 없음).
- KDE 배율 100%. 검은 창에 좁은 바가 보임 (바 자체는 렌더됨).
- 창 최대화 불가, 출력창 리사이즈됨.
- 풀 로그로 확인된 사실:
  - 출력 `WL-1` = 1280x720, 프레임 버퍼 1280x720 정상 할당.
  - TopBar 레이어 서피스 매핑 직후 클라이언트 버퍼 **271x44**로 FBO 생성.
  - 이후 매 프레임 `Primary buffer size mismatch` (DEBUG) 반복.
- 요구: 출력창을 1280x720 등으로 고정해도 좋으니 문제 해소. 리사이즈 억제 희망.

## Diagnosis (확정)

1. mismatch는 무해한 로그 스팸: 단일 가시 서피스(TopBar만, list_len==1)일 때
   장면이 직접 스캔아웃을 시도 → `wlr_output_test_state`에서 271x44 vs
   1280x720으로 실패 → CANDIDATE → 합성 경로로 정상 렌더. 커밋 실패가
   아니라 테스트 실패 로그이므로 `Failed to render output`이 없는 것과 일치.
2. 진짜 버그: TopBar 클라이언트 너비가 271px에 고착. 출력 1280인데 바가
   늘어나지 않음. 용의자: (a) 컴포지터 configure가 첫 커밋 시점에
   구(舊) 앵커 상태로 271/0 너비를 보냄, (b) 클라이언트가 이후 configure를
   무시/미수신. 정체 구간이라 configure 크기 로깅으로 확정 필요.
3. 잔여 스팸은 `wlr_scene_set_direct_scanout(scene, false)`로 제거 가능
   (상시 TopBar 구조에서는 직접 스캔아웃이 성립 불가: 단일 엔트리가
   출력 전체 크기일 때만 성공).

## What to implement

- `Output`: 네스티드(Wayland 백엔드) 출력 크기 고정 — 호스트 configure와
  무관하게 1280x720 유지. 사용자 승인된 방향 (리사이즈 억제).
  - 방안: 호스트 xdg-toplevel configure에 의한 크기 변경을 거부/무시하고
    고정 custom mode 유지. wayland 백엔드 특성상 호스트 창 크기와
    wlr_output 크리를 분리할 수 있는지 구현 중 확인.
- `LayerSurface::configure`에 configure 크기 로그 추가 (원인 확정용,
  후 제거 또는 DEBUG 유지).
- 장면 직접 스캔아웃 비활성화로 mismatch 스팸 제거.
- TopBar 271px 고착 원인 확정 후 수정 (컴포지터 configure 순서 또는
  클라이언트 타이밍).

## Constraints

- `AGENTS.md`: prompts 외 수정 전 허가. LauncherPanel 범위 외.
- 신규 의존성 없음 (wlroots 내장 API만 사용).
