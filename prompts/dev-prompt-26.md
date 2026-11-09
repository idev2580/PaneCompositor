# 개발 요청 26: 앱 컨텍스트 메뉴 등 Wayland 팝업 표시 수정

## 구현할 내용

- 앱의 우클릭 메뉴, 드롭다운, 툴팁 등에 사용하는 xdg_popup이 표시되지 않는 문제를 수정한다.
- 부모 창과 중첩 팝업을 scene에 연결하고 최초 configure, 화면 경계 보정 및 reposition을 처리한다.
- 팝업 클릭을 부모 앱과 연결해 포커스와 입력이 유지되도록 한다. 팝업 종료·부모 종료 시 자원을 정리한다.

## 확인한 원인

Server는 xdg_shell.new_toplevel만 처리한다. new_popup 처리, 팝업 scene 생성 및 초기 configure가 없어 클라이언트가 메뉴를 표시할 수 없다.

## 구현 계획

1. 사용자의 수정 지시에 따라 Popup 클래스를 별도 파일로 추가하고 Server 및 빌드에 연결한다.
2. wlroots의 scene_xdg_surface helper와 popup_unconstrain API로 부모 기준 배치와 TopBar를 제외한 출력 작업 영역 내 위치 보정을 구현한다.
3. 중첩 팝업과 layer-shell 부모도 처리하고, 팝업 surface에서 소유 View를 찾도록 입력 경로를 보완한다.
4. 빌드·기존 테스트와 실제 Wayland popup 클라이언트의 headless 검증으로 configure, 표시, 중첩, reposition 및 입력을 확인한다.

## 라이브러리 검토

이미 사용하는 wlroots가 팝업 scene, 위치 제약과 입력 grab을 제공한다. 추가 라이브러리 없이 기존 API를 사용한다.

## 구현 및 검증 결과

- Popup을 별도 클래스로 추가해 initial configure, 부모 scene 연결, 중첩 메뉴, reposition 및 작업 영역 제약을 처리했다.
- 앱과 layer-shell 부모의 scene을 연결할 수 있도록 data 경로를 설정하고, 팝업 surface에서 부모 View를 찾는 입력 처리를 추가했다.
- 전체 빌드와 기존 자동 테스트 3개 통과.
- 실제 Wayland 클라이언트에서 포인터 우클릭 serial로 popup grab을 요청하고, 최초 configure와 map, 중첩 하위 메뉴, 화면 경계 제약, reposition token, 하위 메뉴 클릭 전달, 바깥 클릭 dismissal 및 모든 popup 정리를 검증했다.
- 메뉴와 하위 메뉴가 열린 채 클라이언트를 종료한 경우에도 컴포지터가 정상 동작하고 popup 목록이 정리됨을 확인했다.
