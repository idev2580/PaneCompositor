# Development Prompt 2: Compositor 입력·Shell 기동과 Shell 선언성 점검

## User request (ko)

프로젝트를 더 진행하기 전에 아래 부분을 점검·리팩토링하고자 함.

1. Compositor는 어떻게 입력을 받고 어떻게 Shell을 켜는가?
- 터치 입력을 받을 수 있는가?
- 처음에 켤 프로그램을 어떻게 해야 바꿀 수 있는가?
- Shell을 위한 지원은 어떻게 이루어지는가?
2. Shell의 각 요소들은 최대한 Blueprint 내에서 선언적으로 정의되는가?
- 코드에서 입력값을 제한하거나 하는 등 선언이 코드로도 어느정도 삐져나가있지 않은가?
- 코드는 잘 분할되어 있으며, 적절하게 함수마다 기능이 이름에 잘 드러나고, 이름으로 애매하다면 한줄 주석으로 입출력과 결과가 설명되는가?

코드를 분석하고, `docs_agents`에 적절한 파일에 마크다운 형식으로 보고서를 작성할 것. 보고서는 반드시 문제점이 있으면 개선방향까지 달아야 함.

## What to implement

- Compositor 입력 경로(포인터/키보드/터치 여부)와 Shell 기동 경로(`ShellProcess`, `PANE_SHELL_EXECUTABLE`, layer-shell 지원) 코드 분석.
- Shell Blueprint(`shell/ui/*.blp`) 대비 C++ 코드(`shell/src/*.cpp`)에 새어 나간 선언(범위/초깃값/레이어셸 속성 등) 식별.
- 파일 분할·함수명·주석 상태 점검 후 문제점+개선방향 포함 마크다운 보고서를 `docs_agents/`에 작성.

## Implementation plan

1. `compositor/{include,src}/*`, `shell/{ui,src,include,resources}/*`, `Readme.md`, 기존 프롬프트를 전수 읽기.
2. 터치/태블릿 처리 유무를 `Server::handleNewInput`, `Cursor`, seat capability 기준으로 확인.
3. `ShellProcess::executable/start/stop`, `Server::run`, `LayerSurface` 지원 범위 정리.
4. `.blp` 대비 `.cpp` 누수(예: `ControlPanel` 스케일 범위, 레이어셸 앵커/마진, 시계 포맷/주기, 런처 행 구성) 목록화.
5. `AGENTS.md` 관례에 따라 `prompts/dev-prompt-2.md` 기록 후 `docs_agents/` 보고서 작성 허가를 받고 작성.
6. 외부 인기 라이브러리로 단순화 가능한 지점이 있으면 보고서에 기재하고 사용 여부를 사용자에게 질문.
