# 개발 요청 41: 제어 패널 Wi-Fi/Bluetooth 잦은 새로고침과 연결 실패 수정

## 사용자 요구 (원문)

- "무선 네트워크 설정이랑 블루투스랑 둘 다 이상해. 새로고침이 너무 잦고, 연결도 못하고 있어."
- 원인 설명(코드 근거 포함) 후 "수정했어?" → 제시한 수정 계획 1~4 진행.
- 작업은 `qt` 브랜치에 직접, PR 없음 (다른 스레드에서 지시).

## 원인

1. 셸 `NetworkControl`/`BluetoothControl`은 데몬 신호가 무엇이든 `reload()`로 상태와 목록 전체를
   다시 받고 `QVariantList`를 통째로 교체한다. QML 뷰는 배열이 바뀌면 행을 전부 다시 만든다
   (Qt 문서: QVariantList 모델은 내용 변경을 알 수 없어 모델을 다시 설정해야 함).
2. 데몬 Bluetooth는 `BluezQt::Manager::deviceChanged`(기기 속성 아무거나 바뀌면 발생, RSSI 포함)를
   `DevicesChanged`로 내보낸다. 검색 중에는 RSSI가 계속 바뀐다.
   데몬 Wi-Fi는 스캔 중 AP가 보일 때마다, 연결 중 장치 상태가 바뀔 때마다 신호를 보낸다.
3. 1+2 때문에 누르는 사이 행 객체가 삭제되어 `clicked`가 발생하지 않음 (추정, 하드웨어 미검증).
4. NetworkManager/BlueZ 연결 호출의 실패 응답을 버려서 실패 원인을 알 수 없음.

## 수정 계획

1. 셸: 키(SSID, 주소) 기준으로 바뀐 행만 갱신하는 목록 모델. 상태 신호에는 목록을 다시 받지 않음.
2. 데몬 Bluetooth: 화면에 보이는 값의 기기 신호만 연결 (name/friendlyName/icon/paired/connected).
3. 데몬 Wi-Fi: `NetworksChanged`를 300ms 모아서 한 번. `ActiveNetworkChanged`는 값이 바뀔 때만.
4. 데몬: 연결 호출 실패와 Wi-Fi 장치 Failed 상태(이유 포함), BlueZ 연결 실패를 로그로 남김.
   셸에 결과를 알리는 API는 추가하지 않음.
5. 결정은 `docs/design/ControlPanel.md`에 기록.

## 결과

- 셸: `KeyedListModel` 추가, `NetworkControl`/`BluetoothControl`이 사용. 상태/목록 다시 읽기 분리.
- 데몬: Bluetooth 기기별 신호만 연결, Wi-Fi/Bluetooth 목록 신호 300ms 모음, 활성 네트워크 값 비교,
  연결 실패 로그.
- 확인: 빌드 경고 없음. `KeyedListModelTest` 포함 ctest 12개 통과(전체 UI 테스트는 기존 환경 문제로 제외,
  제어 패널 UI 테스트 4개는 개별 통과). 별도 QML 프로그램으로 값이 바뀐 행도 델리게이트 객체가
  유지되고 `modelData`가 갱신됨을 확인. 실제 Wi-Fi/Bluetooth 하드웨어로는 확인 못 함.
- 설계 문서: `docs/design/ControlPanel.md` D17~D20.
