# Development Prompt 12: 루트 CMake에서 구성 요소 빌드 통합

## 사용자 요청 / What to implement

compositor/CMakeLists.txt가 형제 shell을 추가하는 구조를 제거하고, 저장소 루트 CMakeLists.txt에서 compositor와 shell을 독립적으로 구성한다. 사용자가 해당 빌드 구조 변경을 직접 요청하여 관련 CMake 파일 및 빌드 문서 수정을 승인했다.

## Plan

1. 루트 CMakeLists.txt에 프로젝트 선언, 공통 실행 파일 출력 경로, CTest 및 PANE_BUILD_COMPOSITOR/PANE_BUILD_SHELL 옵션을 둔다.
2. 루트에서 각 디렉터리를 add_subdirectory로 추가한다. compositor의 shell 참조와 빌드 의존성을 제거한다.
3. 각 하위 프로젝트는 자기 대상과 의존성만 설정하며, 개별 디렉터리에서의 단독 빌드도 유지한다.
4. Readme.md의 루트 빌드/CTest 명령 및 기존 캐시 전환 방법을 갱신한다.
5. 기존 build를 cmake --fresh로 루트 기준으로 재구성하고 전체 빌드와 테스트를 실행한다. 각 구성 요소 단독 구성도 확인한다.

## 라이브러리 검토

기존 CMake의 add_subdirectory, option, CTest 기능으로 해결할 수 있는 빌드 구성 변경이다. 새 외부 라이브러리는 필요하지 않다.

## 결과

- 루트 CMakeLists.txt 추가. 루트가 두 하위 프로젝트, 선택 빌드 옵션, 실행 파일 출력 경로, CTest를 관리한다.
- compositor에서 shell add_subdirectory/add_dependencies 제거. shell의 CTest 초기화는 단독 프로젝트일 때만 실행한다.
- Readme.md 빌드/캐시 전환/테스트 명령 갱신 및 남아 있던 GTK 표기를 Qt Quick으로 정리했다.
- `cmake --fresh -S . -B build -DCMAKE_BUILD_TYPE=Debug` 및 전체 빌드 성공. 기존 build 캐시도 루트 기준으로 전환했다.
- `ctest --test-dir build --output-on-failure`: 2개 테스트 통과.
- /tmp의 별도 빌드 디렉터리에서 compositor/shell 각각 단독 구성, 루트의 각 옵션을 통한 구성 요소별 선택 구성 모두 성공.
- `git diff --check` 통과. 커밋하지 않았다.
