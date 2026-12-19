# 전원 버튼과 덮개 동작 설정 (요구사항 14번)

## 사용자 지시 (원문, 2026-12-19, `prompts/dev-prompt-54.md` 14번)

14. 전원버튼 관련 설정 추가: 전원버튼 누르면 화면 끄고 다시 누르면 켜는 옵션 만들어야 함. 나중에 절전과도 연결할 것. 당연하지만 노트북 덮개 덮을 시의 행동 설정도 같은 곳에서 함.

분류(`docs/design/RequirementsPlan.md`): 독립 작업(묶음 E), 핵심 디자인 결정 겸 지침("나중에 절전과 연결할 수 있는 구조").
브랜치: `qt-e-power` (qt 브랜치에서 갈라짐, 마지막에 qt 브랜치에 합침).

## 구현할 것

1. 설정앱에 "전원" 항목을 추가하고, 전원 버튼 동작과 덮개를 닫을 때의 동작을 같은 페이지에서 고른다.
2. 전원 버튼 동작 "화면 끄기/켜기": 누르면 모든 화면을 끄고, 다시 누르면 켠다.
   다른 선택지 "시스템 기본"은 지금처럼 logind가 처리한다.
3. 덮개를 닫을 때의 동작: 선택지는 사용자에게 확인 중(추천안: 시스템 기본 / 화면 끄기 / 아무것도 안 함).
   덮개를 열면 다시 켠다.
4. 나중에 절전을 붙일 수 있게, 두 설정이 같은 동작 목록(문자열 값)을 쓰고
   동작 실행을 한 곳(컴포지터 PowerManager)에서 처리한다. 절전은 이번에 넣지 않는다.

## 구현 계획

- 컴포지터
  - `PowerManager`: 설정값 보관, logind 하위 수준 억제 잠금(`handle-power-key`, `handle-lid-switch`)을
    "시스템 기본"이 아닐 때만 잡고, 화면 끄기/켜기를 처리한다.
  - `Output`: 화면 끄기 상태(blank)를 디스플레이 설정의 enabled와 따로 관리한다. 꺼진 동안 들어온
    설정은 보관했다가 켤 때 적용한다.
  - `Keyboard`: KEY_POWER를 PowerManager에 넘긴다. `Switch`: 덮개 스위치(libinput switch) 이벤트를 넘긴다.
  - `PowerDbus`: `org.pane.Compositor.Power` (설정 적용 엔드포인트).
- 설정 데몬: `PowerService`(`org.pane.Settings.Power`, JSON `power` 섹션 저장) + `PowerClient`(컴포지터에 적용).
- 설정앱: `PowerSettingsClient` + `PowerDetail.qml`, 사이드바에 "Power".
- 문서: `docs/design/Power.md`, `docs/Dbus.md`.

## 확인

- 미니PC에서 빌드와 테스트, 실제 실행에서 가상 전원 키·덮개 입력을 넣고 캡처로 확인.
