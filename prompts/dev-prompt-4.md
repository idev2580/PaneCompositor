# Development Prompt 4: TopBar 풀너비 미적용 + "Primary buffer size mismatch" 진단

## User request (ko)

TopBar가 화면 가로를 꽉 채우지 않는다. 실행하면 Compositor에서
`[backend/wayland/output.c:433] Primary buffer size mismatch` 오류가 반복된다.
뭐가 문제인지 진단해 달라는 요청.

## What to implement (plan)

1. wlroots 0.20 `backend/wayland/output.c:433` 주변 코드에서 해당 오류의 정확한
   발생 조건 확인 (로컬 소스/rpm 또는 업스트림 태그 대조).
2. 재현 시도 (네스티드/헤드리스) 및 우리 코드 경로 대조:
   - `compositor/src/Output.cpp` (모드 설정·frame 커밋·request_state 처리)
   - `compositor/src/LayerSurface.cpp` (TopBar 레이어 서피스 configure·너비)
   - `shell/src/TopBar.cpp` + `shell/ui/top-bar.blp` (앵커·사이즈 요청)
3. TopBar가 풀너비가 아닌 원인과 버퍼 오류의 인과관계 판정
   (동일 원인인지, 별개인지).
4. 진단 보고 + 수정 제안. prompts 외 파일 수정은 사용자 허가 후.

## Constraints

- `AGENTS.md` 관례: prompts 기록 우선, 파일 수정 전 허가, 신규 의존성 필요시 질문.
- LauncherPanel은 범위 외.
