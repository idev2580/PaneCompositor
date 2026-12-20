# 잠금화면과 PIN (요구사항 15번, 묶음 I)

## 사용자 지시 (원문, `prompts/dev-prompt-54.md` 15번)

15. 잠금화면 구현 필요. 잠금화면 전용 PIN 설정 기능도 필요. 당연히 잠금화면도 단축키(Win+L) 존재

## 질문에 대한 답 (원문, 2026-12-20, `docs/design/RequirementsPlan.md` 7절)

- 3. 둘 다인데, 비밀번호 모드랑 PIN 모드 둘 다 있게 해. PIN 설정 안하면 비밀번호가 기본, 설정하면 PIN 우선
- 4. 그건 설정에 따라 달라져야 해. 화면 끌 때 잠금 옵션이 있어야 하고, 화면 자동끄기랑 자동잠금도 있어야 해.

## 진행 방식 (원문, 2026-12-20)

- 그 다음에 병렬 진행 가능한 것들은 전부 다 스레드 나눠서 브랜치도 분리해서 진행해. 그러면 병렬로 가능하잖아.
- 그리고 마지막에 qt 브랜치에 다 합쳐.
- 설계의뢰는 애매한 부분 있으면 물어봐.

## 설계

`docs/design/LockScreen.md`

## 설계 질문에 대한 답 (원문, 2026-12-20, 이 스레드)

1. 다른 건 없어? 직접 만드는게 나아보이는데?
2. 디자인 잘했어. 시안대로 가
3. ㅇㅇ
4. ㅇㅇ
5. 일단 빼
6. ㅇㅇ
7. 전원
8. 아니? 전부 띄워
9. 꺼진 후 N초 단위로 설정

결정 카드("화면 끌 때 잠금"과 자동잠금): 하나로: 켜면 꺼진 뒤 N초에 잠금

질문 내용과 반영은 `docs/design/LockScreen.md` 7절.

## 구현할 것

- 컴포지터: ext-session-lock-v1 잠금. 잠긴 동안 창·바·런처를 숨기고 출력마다 검은 바탕, 입력은 잠금 화면에만. 컴포지터가 띄운 pane-lockscreen만 잠금 프로토콜을 쓸 수 있게. 잠금 프로그램이 죽어도 잠긴 채로 다시 띄움.
- Win+L로 잠금 (qt-j-shortcuts 브랜치와 합칠 때 단축키 표로 옮김).
- 절전 전에 잠금 (logind PrepareForSleep, delay inhibitor).
- 화면 끌 때 잠금: 켬/끔 + 꺼진 뒤 N초(0 = 즉시). 기본 켬, 0초(제안, 기본값에 대한 사용자 답은 없음). 화면 끄기 자체는 전원 쪽(qt-e-power 브랜치).
- pane-lockscreen: 모든 모니터에 시계, 날짜, 사용자, 입력칸, (PIN 모드) 숫자 패드. 비밀번호 모드(PAM)와 PIN 모드. PIN이 없으면 비밀번호, 있으면 PIN 먼저. "Use password"/"Use PIN" 전환 버튼. 틀린 횟수 제한 없음.
- PIN: 숫자만 4자리 이상. 해시만 저장. 설정·변경·해제는 설정앱에서 계정 비밀번호 확인 후 설정 데몬이 한다.
- 설정앱 Lock Screen 페이지, 설정 데몬 `org.pane.Settings.Lock`, 컴포지터 `org.pane.Compositor.Session` (`docs/Dbus.md`).
- 모든 버튼에 아이콘(숫자 키는 숫자 자체가 아이콘 역할, 시안대로).

## 구현 계획

1. 컴포지터: `SessionLock`, `LockscreenProcess`, `ScreenOffLock`, `SleepLock`, `SessionDbus`, 시험용 `TestInput`. 입력·포커스·단축키 차단.
2. `lockscreen/`: Qt 셸 통합(ext-session-lock-v1), 잠금 창, PAM 확인, PIN 해시(libxcrypt yescrypt).
3. 설정 데몬 `LockService`와 컴포지터 적용, 설정앱 `LockDetail.qml`.
4. 미니PC에서 빌드하고 headless 컴포지터에 가상 키·포인터 입력을 넣어 캡처로 확인.
5. 서브에이전트 3개로 서로 다른 방향의 검토 후 수정.
6. qt 브랜치에 합칠 때 할 일은 `docs/design/LockScreen.md` 8절.
