# 개발 요청 43: Wi-Fi 나머지 수정 (KDE 저장 네트워크, 목록 순서, 연결 상태)

## 사용자 요구 (원문)

- "대체 뭘 고친 거야. 스캔 미친년마냥 도는거 빼고 고쳐진게 없어. 특히 KDE에서 이미 등록된 네트워크 접속이 안돼."
- "그냥 새 네트워크도 접속 안되고"
- "UI도 문제인게 연결 상태를 알 수가 없어. 접속을 시도하고 있는지. 접속이 된 건지. 뭐 아무것도 안뜨잖아"
- 인증 창(dev-prompt-42) 후 "다시 그 작업들로 돌아가."

## 원인 (코드·문서 확인)

1. KDE(plasma-nm)는 Wi-Fi 비밀번호를 기본으로 에이전트 소유(psk-flags=1)로 저장한다
   (`plasma-nm/libs/editor/uiutils.cpp` `setConnectionDefaultPermissions`). NetworkManager는 연결할 때
   비밀 에이전트에 비밀번호를 요청하는데, Pane 세션에는 비밀 에이전트가 없다.
2. 새 네트워크: 모든 사용자용 연결 추가는 `settings.modify.system`(auth_admin_keep) → 인증 에이전트 필요
   → dev-prompt-42에서 해결. 연결 생성 방식은 그대로 둔다.
3. 목록 순서: NetworkManagerQt `WirelessDevice::networks()`가 `QHash` 순서 그대로 → 갱신마다 순서가 바뀜.
4. UI에 연결 중/연결됨/실패 표시가 없음.

## 구현 계획

1. 데몬 `WifiSecretAgent`(NetworkManager::SecretAgent): `802-11-wireless-security`의 psk 요청이 사용자
   상호작용 허용(AllowInteraction/RequestNew)으로 오면 `PasswordRequested(ssid)` 신호로 셸에 묻고,
   `ProvidePassword(ssid, password)`로 받은 값을 NetworkManager에 돌려준다. 연결이 성공하면 그 연결의
   psk를 NetworkManager 저장(psk-flags 0)으로 바꿔 다음부터는 묻지 않는다. 취소/상호작용 불가 → 오류.
2. 데몬 `GetNetworks` 정렬: 연결된 것 → 저장된 것 → 나머지, 각 묶음은 SSID 이름순(대소문자 무시).
3. 데몬 상태: `GetNetworks` 항목에 `state`("connecting"/"connected"/""), `error`(마지막 실패 이유) 추가.
   Bluetooth `GetDevices` 항목에 `state`("pairing"/"connecting"/""), `error` 추가.
4. 셸: 비밀번호 요청을 Wi-Fi 페이지의 비밀번호 칸으로 표시, 행마다 상태/실패 이유 표시.
5. 결정은 `docs/design/ControlPanel.md`에 기록.

## 결과

- 데몬: `WifiSecretAgent`, `NetworkOrder`, Wi-Fi/Bluetooth `state`·`error`, 비밀번호 요청 D-Bus API.
- 셸: 비밀번호 요청 표시, 행별 상태.
- 확인: 빌드 경고 없음, ctest 16개 통과(`NetworkOrderTest` 추가), 제어 패널 UI 테스트 7개 개별 통과
  (`test_controlPanelWifiStatus`, `test_controlPanelBluetoothStatus` 추가). 실제 NetworkManager/BlueZ로는 확인 못 함.
- 설계 문서: `docs/design/ControlPanel.md` D21~D24.
