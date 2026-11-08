# Development Prompt 14: 트랙패드 및 터치스크린 입력 지원

## 사용자 요청 / What to implement

컴포지터에서 트랙패드와 터치스크린을 모두 사용할 수 있도록 입력 기능을 추가한다.

## Plan

1. 기존 wlroots 포인터 입력 경로와 장치 수명 관리 구조를 확인한다.
2. 기존 포인터 이동·클릭·스크롤 경로를 유지하고 wlroots 포인터 제스처 프로토콜로 스와이프·핀치·홀드를 클라이언트에 전달한다. libinput 직접 의존성은 추가하지 않는다. 탭 클릭 활성화와 스크롤 방식 등 장치 설정은 추후 구현한다.
3. 별도 Touch 클래스로 터치스크린 장치와 멀티터치 접점을 관리한다. 화면 좌표 변환, 대상 surface 선택, 포커스, down/motion/up/frame/cancel 전달, 장치 제거 시 정리를 구현한다.
4. Server의 터치 장치 등록과 seat capability, Cursor의 공통 좌표/대상 조회, Wlroots 헤더 및 CMake 의존성과 소스 목록을 연결한다.
5. 빌드와 가능한 입력 검증을 수행하고 실제 하드웨어 검증 여부를 명시한다.

## 승인 및 범위 확정

사용자가 wlroots 내에서 입력 지원을 우선 구현하도록 승인했다. 장치 설정은 이번 범위에서 제외한다.

AGENTS.md에 따라 prompts 외 파일은 사용자 승인 후 수정했다. 변경 파일은 compositor/CMakeLists.txt, compositor/include/pane/{Server,Cursor,Wlroots}.hpp, compositor/src/{Server,Cursor}.cpp 및 새 Touch.hpp/Touch.cpp, PointerGestures.hpp/PointerGestures.cpp이다.

외부 라이브러리 검토 결과 기존 wlroots API로 구현 가능하므로 신규 의존성이나 libinput 직접 호출을 추가하지 않았다.

## 검증 결과

- `cmake --build build --target pane-compositor -j2` 통과, 컴파일 경고 없음.
- `/tmp/pane-input-test.cpp` 임시 통합 검증에서 실제 Wayland 클라이언트와 headless/pixman 백엔드를 사용했다. 샌드박스의 클라이언트 생성 제한으로 승인 후 샌드박스 밖에서 실행했다.
- 스와이프·핀치·홀드 전달 및 값·취소 상태, 두 터치 장치의 동일한 로컬 ID 구분, down/motion/up/frame, surface 밖 이동 시 좌표, 취소, 장치 제거, surface 파괴, seat capability 갱신 검증 통과.
- `git diff --check` 통과.
- 실제 트랙패드와 터치스크린 하드웨어 검증은 수행하지 않았다.
