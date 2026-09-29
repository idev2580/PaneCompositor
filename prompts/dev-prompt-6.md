# Development Prompt 6: LayerSurface configure 로그 스팸 제거

## User report (ko)

TopBar 풀너비 수정은 동작함. 그러나 `LayerSurface.cpp`에 추가한 진단 로그가
매 프레임 출력되어 스팸이 됨:

`Configuring layer surface: desired=0x44 anchor=13 actual=1280x44 area=(0,0 1280x720)`

## Reading (로그가 증명한 것)

- `desired=0x44`: 너비 0 = 스트레치 요청. `resizable: true` 수정이 통했음.
- `anchor=13` = TOP|LEFT|RIGHT. 앵커 정상.
- `actual=1280x44`: 클라이언트가 풀너비 1280으로 정착. TopBar 고착 해결됨.
- 즉 진단 로그는役目를 다함. 남은 일은 스팸 제거.

## What to implement (options)

- 방안 A (권장): 값이 바뀔 때만 로그. `desired/anchor/actual/area`를
  멤버에 기억하고 달라질 때만 출력. 장기 진단 가치 유지 + 평소 무음.
- 방안 B: 로그 완전 제거. 파일 1곳 삭제.

공통: 재빌드 후 사용자에게 `Configuring layer surface`가 시작 시 1회만
나오는지 확인 요청 (이 환경에서는 소켓 생성 차단으로 실행 검증 불가).

## Constraints

- `AGENTS.md`: prompts 외 수정 전 허가 (아래 질문으로 받음).
- 신규 의존성 없음.
