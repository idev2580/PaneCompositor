# 단축키 커스텀 (요구사항 16번, 묶음 J)

## 사용자 지시 (원문)

- `prompts/dev-prompt-54.md` 16번: "모든 단축키는 커스컴 가능해야 함. 설정앱."
- 설계 질문 5번 "(16) 기존 단축키의 키만 바꾸는 것인가요, 새 단축키를 만드는 것까지인가요?"의 답 (2026-12-20): "기존 단축키까지만 일단 구현"
- 설계안 질문의 답 (2026-12-20 05:46 KST):
  1. ㅇㅇ
  2. 고정
  3. ㅇㅇ
  4. 여러개

질문 원문은 `docs/design/Shortcuts.md` "여쭤본 것과 답"에 있다.

## 구현할 것

- 컴포지터에 고정 코드로 있는 단축키(Win 단독 = 런처, Alt+F1 = 다음 창, Alt+Esc = 컴포지터 종료)를 설정앱에서 바꿀 수 있게 한다.
- Win 단독 단축키는 Win을 뗐을 때, 그 사이 다른 키가 없었으면 실행한다.
- Ctrl+Alt+F1~F12 VT 전환은 고정으로 둔다.
- 한 동작에 키를 여러 개 붙일 수 있다.
- 창 안의 Esc(패널 닫기, 인증 창 취소)는 범위 밖이다.

## 구현 계획

설계: `docs/design/Shortcuts.md`

1. 컴포지터: `ShortcutKey`(키 문자열 해석·생성), `ShortcutActions`(동작 목록과 기본값), `ShortcutTable`(현재 키와 검색), `Shortcuts`(동작 실행, Win 단독 처리, 키 캡처), `ShortcutDbus`(`org.pane.Compositor.Shortcuts`). `Keyboard::handleShortcut`의 고정 코드를 표 검색으로 바꾼다.
2. 데몬: `SettingsStore`에 `"shortcuts"` 구역, `ShortcutClient`(컴포지터 호출), `ShortcutService`(`org.pane.Settings.Shortcuts`), 시작 시 저장값 적용.
3. 설정앱: `ShortcutSettingsClient`, 사이드바 "Shortcuts", `ShortcutsDetail.qml` (아이콘 버튼만).
4. 테스트: 키 문자열, 표 검증, 저장소.
5. 미니PC에서 빌드(`flock /tmp/pane-build.lock`, `-j4` 이하), 중첩/headless 컴포지터에 키 입력을 넣어 확인하고 캡처를 첨부한다.
