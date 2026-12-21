# 프로젝트 라이선스 적용: MIT + NO CLAUDE License (MITNC-1.0)

## 사용자 요청 요약

- 프로젝트 전체 라이선스로 `MIT + NO CLAUDE License (MITNC-1.0)` (`SPDX-License-Identifier: LicenseRef-MITNC-1.0`, 출처: `the-shop/mitnc`)을 적용한다.
- 저작권 표기: `Copyright (c) 2026 idev2580`
- 적용 범위:
  1. 루트 `LICENSE` 파일 생성
  2. `Readme.md`에 라이선스 섹션 추가 (외부 리소스 별도 라이선스 안내 포함)
  3. 모든 자체 소스 파일(`.hpp`, `.cpp`, `.qml`, `CMakeLists.txt`, `scripts/*.sh`, `packaging/pane-session.in`) 상단에 `SPDX-License-Identifier: LicenseRef-MITNC-1.0` 및 `SPDX-FileCopyrightText: 2026 idev2580` 헤더 추가 (외부 리소스인 `assets/icons/*`, `*/protocols/*.xml` 제외)
- 빌드 및 전체 `ctest` 검증 후 커밋 및 푸시.
