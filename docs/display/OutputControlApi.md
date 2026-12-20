# 출력 제어 C++ API (컴포지터 내부)

D-Bus 어댑터(`DisplayDbus`)는 이 API만 호출한다. wlroots 호출은 `Output` 안에만 있다.

## 구조체 (`pane/DisplayConfig.hpp`)

### DisplayMode

백엔드 보고 모드 1건. `refresh`는 mHz이며 모르면 0.

| 필드 | 타입 | 의미 |
|---|---|---|
| `width` / `height` | `int32_t` | 해상도 |
| `refresh` | `int32_t` | 주사율(mHz) |
| `preferred` | `bool` | 권장 모드 |
| `current` | `bool` | 현재 적용 중 |

### DisplayInfo

출력 상태 스냅샷. `x`/`y`는 레이아웃 좌표, `transform`은 0~7.

`name`, `description`, `make`, `model`, `serial`(모두 `""` 가능),
`width`, `height`, `refresh`, `scale(double)`,
`transform(uint32_t)`, `x`, `y`, `enabled`, `primary`.

### DisplayConfig

부분 변경 요청. `has*`가 선 필드만 적용된다.

| 플래그 | 동반 필드 |
|---|---|
| `hasMode` | `width`, `height`, `refresh`(0이면 자동 선택) |
| `hasScale` | `scale` |
| `hasTransform` | `transform` |
| `hasPosition` | `x`, `y` |
| `hasEnabled` | `enabled` |

## Output (`pane/Output.hpp`)

| 멤버 | 동작 |
|---|---|
| `name()` | 커넥터 이름 (`wlr_output->name`) |
| `wlrOutput()` | 내부 `wlr_output*` (Server의 primary 조회용) |
| `modes()` | `DisplayMode` 목록. `wl_list` 순회로 수집하고, 비었으면 현재 모드 1건을 합성 (`DisplayModes::withCurrentModeReport`) |
| `info(primary)` | 현재 상태 + 레이아웃 박스 위치를 `DisplayInfo`로 반환 |
| `apply(config)` | 상태 commit 후 성공 시 위치 이동. 성공 여부 반환 |

`apply`의 모드 결정: 정확히 일치하는 모드 우선, `refresh == 0`이면 현재→권장→첫 번째 순의 같은 해상도, 없으면 custom mode. 값 검증(범위·짝 맞춤)은 D-Bus 층에서 끝나고, 이 층은 유효한 입력을 가정한다.

## Server (`pane/Server.hpp`)

| 멤버 | 동작 |
|---|---|
| `outputNames()` | 출력 이름 목록 |
| `findOutput(name)` | 이름으로 `Output` 조회 (const/non-const) |
| `applyOutput(name, config)` | `Output::apply` 호출 후 성공 시 `OutputChanged` 발생 |
| `primaryOutputName()` | 저장된 메인 화면 이름 (`""` 가능) |
| `setPrimaryOutput(name)` | 존재 확인 후 저장. `""`는 해제. 성공 시 `OutputChanged` 발생 |
| `placementArea(nullptr)` | primary가 있으면 그것을, 없으면 중앙 출력을 기준으로 사용 |

primary는 이름 문자열로만 추적한다. 출력이 제거돼도 이름은 남고, 같은 이름이 다시 나타나면 자동으로 다시 메인 화면이 된다.
