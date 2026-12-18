# 개발 요청 45: KDE에 저장된 Wi-Fi 비밀번호를 다시 묻지 않기 (QtKeychain)

## 사용자 요구 (원문)

- "KDE에 등록된 네트워크 접속이 안된다니까?"
- "등록된 네트워크인데 왜 내가 네트워크 비번을 또 넣어"
- QtKeychain 설명 후: "qt6 keychain 써 그러면."

## 원인 (태블릿 확인, 2026-12-19)

- Plasma가 저장한 네트워크는 psk-flags=1(에이전트 소유)이고 비밀번호는 KWallet에 있다. Pane의 secret agent는 KWallet을 읽지 않고 사용자에게 묻는다.
- Welcome_KAIST는 WPA-EAP(PEAP)이고, secret agent가 WPA-PSK/SAE가 아니면 NoSecrets로 거절해서 "Wrong or missing password"로 실패한다.

## 구현 계획

1. 데몬에 QtKeychain(Qt6Keychain) 의존성을 추가한다.
2. `WifiStoredSecrets`: plasma-nm과 같은 서비스 "Network Management", 키 `{uuid};<setting 이름>`, JSON 값을 읽어 NetworkManager에 넘길 비밀로 만든다.
3. `WifiSecretAgent`: `802-11-wireless-security`(WPA-PSK/SAE)와 `802-1x`(EAP 비밀번호) 요청을 받는다. RequestNew가 아니면 먼저 키체인에서 읽고, 충분하면 그대로 답한다. 없을 때만(상호작용 허용 시) 사용자에게 묻는다. 802-1x는 `password` 칸으로 묻는다.
4. 결정은 `docs/design/ControlPanel.md` D28에 기록. Readme 의존성 추가.
