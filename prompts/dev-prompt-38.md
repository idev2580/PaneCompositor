# 개발 요청 38: 디스플레이 설정 전달 시 모르는 키 처리 수정

## 사용자 요구 (원문 요약)

- dev-prompt-37 중 발견: 데몬이 저장값을 복원할 때 `rotation_offset`/`touch`를 컴포지터
  `ApplyOutput`에 같이 보내고, 컴포지터는 모르는 키 하나 때문에 설정 전체를 거부한다.
- 두 가지 모두 고친다.
  1. 컴포지터(`DisplayConfigWire`): 모르는 키가 있으면 경고만 남기고 무시, 나머지 설정은 적용.
  2. 데몬: 어떤 경로든 컴포지터에는 알려진 키만 보낸다.
- 결정 사항은 설계 문서로 기록한다.

## 근거 코드

- `settings-daemon/src/Daemon.cpp` `applyStoredConfigs`: 저장 항목에서 `auto_rotate`만 제거 후 전송.
- `settings-daemon/src/DisplayService.cpp` `ApplyOutput`: `auto_rotate`, `rotation_offset` 제거 후 전송.
- `compositor/src/DisplayConfigWire.cpp` `applyConfigEntry`: 모르는 키 → `"Unknown config key"`로 거부.
  `parseDisplayConfig`: i/u/d/b 외 타입(예: `touch`의 `as`) → `"Malformed config entry"`로 거부.

## 구현 계획

1. 컴포지터
   - `DisplayConfigBuilder`에 무시한 키 목록(`ignoredKeys`) 추가.
   - `applyConfigEntry`: 모르는 키는 타입과 상관없이 `ignoredKeys`에 넣고 통과.
     알려진 키의 타입/값 오류는 지금처럼 거부.
   - `parseDisplayConfig`: i/u/d/b 외 타입은 `sd_bus_message_skip`으로 값을 건너뛰고
     타입을 "지원 안 함"으로 표시해 `applyConfigEntry`에 넘김 (모르는 키면 무시, 알려진 키면 타입 오류).
   - `DisplayDbus::methodApplyOutput`: 무시한 키가 있으면 `wlr_log(WLR_ERROR...)`가 아닌 경고 수준 로그.
   - `DisplayConfigWireTest`: 모르는 키 거부 테스트를 "무시 + 나머지 적용" 테스트로 변경.
2. 데몬
   - 컴포지터가 받는 키 목록을 한 곳(`CompositorClient::applyOutput`)에서 거른다.
     어떤 호출 경로든 이 함수를 지나므로 경로마다 제거 코드를 반복하지 않는다.
     걸러진 키가 있으면 디버그 로그.
3. 문서: `docs/design/DisplayConfigKeys.md`에 결정과 이유 기록. `docs/display/CompositorDisplayDbus.md` 동작 갱신.

## 결과

- 로그 수준: wlroots에 경고 수준이 없어 `WLR_INFO` 사용 (설계 문서 K3).
- 데몬 필터는 `CompositorConfigKeys`(별도 파일)로 분리하고 단위 테스트 추가.
- 확인: `DisplayConfigWireTest` 통과(시스템 g++ + libsystemd), 실제 sd-bus 메시지로
  `rotation_offset`(s)·`touch`(as) 무시 + `scale`·`enabled` 적용 확인, 알려진 키 `scale`에
  `s` 타입은 거부 확인. 데몬 빌드 경고 없음, 데몬 ctest 9/9 통과.
- 미확인: `DisplayDbus.cpp`는 wlroots가 없는 환경이라 컴파일하지 못함.
