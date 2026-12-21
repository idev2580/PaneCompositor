# Pane 기본 앱 목록 설치
pane-mimeapps.list를 추가하고 설치 스크립트를 수정한다. Gwenview가 없을 때 GNOME 이미지 뷰어를 사용하는 등 순서가 있는 후보 목록을 지원한다.
Freedesktop 규격과 로컬 앱 ID를 확인하고 설치 경로 및 제거 처리를 검토한 뒤 격리된 환경에서 우선순위를 검증한다.

사용자 승인에 따라 scripts/uninstall.sh에 설치한 pane-mimeapps.list 제거를 추가하고 임시 설치 경로에서 dry-run으로 확인한다.
