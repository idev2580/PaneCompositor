# 공개 준비: `Install.md` 작성 및 `Readme.md` 다듬기

## 사용자 요청 요약

- PaneCompositor 공개를 앞두고 문서를 정비한다.
- `Install.md`를 새로 작성하여 OS별 의존 패키지를 **개발(빌드) 기준**과 **사용자(런타임) 기준**으로 나누어 정리한다.
- 대상 OS는 다음 4개만 고려한다:
  - **Debian** (Testing `forky` / Unstable `sid`)
  - **Fedora** (44+)
  - **Arch Linux**
  - **openSUSE Tumbleweed**
- `Readme.md`를 현재 프로젝트 상태(7개 구성 요소, 최신 기능, 설치/실행 방법, 단축키, 로드맵, 라이선스)에 맞게 공개용으로 다듬는다.

## 구현 계획

1. **의존성 조사 및 공식 패키지명 검증**
   - 루트 및 7개 서브프로젝트(`compositor`, `shell`, `lockscreen`, `osk`, `polkit-agent`, `settings-application`, `settings-daemon`)의 `CMakeLists.txt`, QML `import`, D-Bus 서비스, 외부 실행 파일, `packaging/`, `scripts/install.sh`에서 빌드 및 런타임 의존성을 전부 추출한다.
   - 최소 버전 요구사항(`wlroots 0.20` with Xwayland, `Qt >= 6.9` + private headers, `KF6Kirigami >= 6.16`, `CMake >= 3.24`)을 기준으로 4개 배포판 공식 패키지 저장소에서 정확한 패키지명을 검증한다.
2. **`Install.md` 작성 (영문, 사용자 승인 후 생성)**
   - 공통 요구 버전 및 배포판 지원 버전 요약표(Debian Testing/Sid, Fedora 44+, Arch Linux, openSUSE Tumbleweed).
   - 4개 OS별 의존 패키지를 **사용자(Runtime: 필수 / 기능별 선택)**와 **개발(Development: 빌드 도구 및 개발 헤더)** 기준으로 분리해 설치 명령어와 함께 정리.
   - 소스 빌드, 컴포넌트별 CMake 옵션, 테스트(`ctest`), 설치(`scripts/install.sh` / `cmake --install`), 제거(`scripts/uninstall.sh`) 절차 안내.
   - Fedora/Arch 환경에서의 PAM 설정 주의사항(`common-auth` vs `system-auth`) 명시.
3. **`Readme.md` 다듬기 (영문, 사용자 승인 후 수정)**
   - 구버전 내용(구 마일스톤, 미구현으로 적힌 D-Bus API, openSUSE 전용 구 빌드 패키지 목록 등)을 현재 코드베이스 기준으로 갱신.
   - 프로젝트 개요, 7개 구성 요소 및 책임 분리, 구현된 주요 기능, `Install.md`로 연결되는 빠른 시작(빌드·설치·실행·테스트), 기본 단축키 표, 문서 링크, 향후 로드맵(Window space, Workspace, Extension manager), 라이선스(MITNC-1.0) 순으로 정리.
