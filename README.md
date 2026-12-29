# OnePad

**abxylute 3D One 컨트롤러를 Steam Deck 컨트롤러처럼 — Use the abxylute 3D One's controller like a Steam Deck controller**

[한국어](#한국어) · [English](#english) · [Releases](https://github.com/nautymac/OnePad/releases)

---

## 한국어

### 목적

3D One 핸드헬드에 내장된 컨트롤러(터치패드 2개, 백버튼(L4, R4) 2개, 자이로)를 **최대한 Steam Deck 컨트롤러처럼** 쓰기 위한 프로그램입니다. 목적은 편의성입니다.
Steam에서는 Steam Input이 이 컨트롤러를 진짜 Steam Deck 컨트롤러로 인식하므로 트랙패드·자이로·백버튼을 Steam 컨트롤러 설정 화면에서 게임별로 매핑할 수 있고,
Steam 밖(데스크톱, 일반 프로그램)에서는 터치패드가 마우스, 백버튼(L4, R4)이 마우스 버튼으로 동작합니다. 가상 패드 에뮬레이터(ViGEm 등)는 쓰지 않습니다.

### Steam 컨트롤러와 다른 점 (꼭 읽어 주세요)

- **L5 / R5 백버튼이 없습니다.** 3D One에는 백버튼이 좌우 하나씩뿐이라 L4 / R4로만 잡힙니다. Steam 설정에서 L5 / R5에 넣은 동작은 발동하지 않습니다.
- **터치패드에 물리 클릭이 없습니다.** 그래서 OnePad가 **짧은 탭(톡 치기)을 트랙패드 클릭으로** 바꿔 보냅니다. Steam 설정의 "트랙패드 클릭"에 넣은 동작은 탭으로 발동하고, 두 번 탭은 더블클릭이 됩니다. 손가락을 올려 두거나 움직이는 것은 "터치"일 뿐 클릭이 아니며, 꾹 누르는 압력 클릭도 없습니다.
- 그 밖의 것(버튼, 스틱, 트리거, 트랙패드 터치·이동, 자이로, Steam/QAM 버튼)은 Steam Deck 컨트롤러와 같이 동작합니다.

### 용어와 예시

- **백버튼(L4, R4)**: 3D One 뒷면의 버튼 두 개. 왼쪽이 L4, 오른쪽이 R4이고 Steam에는 Steam Deck의 L4 / R4로 전달됩니다(펌웨어 이름은 M1/M2).
  - 예: Steam의 Azahar 설정에서 L4 = Tab → Azahar에서 L4를 누르면 Tab이 들어감.
  - 예: 데스크톱에서는 L4 = 왼쪽 클릭, R4 = 오른쪽 클릭(onepad.ini `[grip.left]`/`[grip.right]`의 `action=mouse:left` / `mouse:right`). `key:ALT+TAB`처럼 키 조합도 가능.
- **패드 모드 "마우스 / 스크롤 / D패드"**: OnePad가 패드 좌표를 읽어 직접 변환하는 모드. 기본은 오른쪽 패드 = 마우스, 왼쪽 패드 = 스크롤.
- **패드 모드 "펌웨어: …"**: 패드 처리를 OnePad가 아니라 **컨트롤러 펌웨어**에 맡기는 모드. Gear 설정 앱에서 고르던 것과 같습니다.
  - 펌웨어: 터치패드 — Windows 정밀 터치패드로 잡힘(두 손가락 스크롤 등 Windows 제스처, 움직일 때 진동). OnePad의 탭 클릭·민감도는 적용 안 됨.
  - 펌웨어: 휠 — 마우스 휠로 잡힘.
  - 펌웨어: 왼쪽 스틱 / 오른쪽 스틱 — Xbox 패드의 스틱으로 잡힘. 예: Steam 없이 돌리는 게임에서 오른쪽 패드를 조준 스틱으로.
- **시프트**: `action=modeshift`로 둔 백버튼(L4 또는 R4)을 **누르고 있는 동안만** 바뀌는 패드 모드. 키보드 Shift처럼 "누른 채로 다른 기능".
  - 예: 오른쪽 패드가 평소 마우스, 시프트가 스크롤이면 R4를 누른 채 패드를 밀 때만 스크롤. 기본 설정(백버튼 = 마우스 클릭)에서는 쓰이지 않음.

### 동작하는 기능

| 기능 | 상태 |
|---|---|
| Steam이 3D One을 **Steam Deck 컨트롤러**로 인식 (USB/IP로 꽂는 가상 USB 장치, 28DE:1205) | ✅ |
| Steam 게임·Steam 창에서는 버튼·스틱·트리거·트랙패드·백버튼(L4/R4)·자이로가 전부 Steam Input 설정을 따름 | ✅ |
| 트랙패드 **탭 = 트랙패드 클릭**, 두 번 탭 = 더블클릭 (Steam 안팎 모두) | ✅ |
| 데스크톱·비Steam 프로그램: 오른쪽 패드 = 마우스 포인터, 왼쪽 패드 = 스크롤 휠, 탭 = 왼쪽 클릭. 민감도·스크롤 속도·축 반전 설정 | ✅ |
| 데스크톱: 왼쪽 백버튼 = 왼쪽 클릭, 오른쪽 백버튼 = 오른쪽 클릭 (키 조합, 모드 전환, 자이로 홀드로 바꿀 수 있음) | ✅ |
| 선택: OnePad의 마우스/스크롤 대신 **Steam 데스크톱 레이아웃을 데스크톱 전체에서 사용** (트레이 → "데스크톱에서도 Steam 데스크톱 레이아웃 사용", 기본 꺼짐, [설정](#설정) 참고) | ✅ |
| **실제 Xbox 패드를 Steam에서만 숨김**(HidHide 역방향 모드, 기본): Steam은 Steam Deck 컨트롤러 하나만 보고, 그 밖의 모든 게임·에뮬레이터·프로그램은 실제 Xbox 패드를 **직접** 읽음 → 앱별 설정 없이 입력 지연 최소. Steam이 실제 패드를 2P로 잡아 입력이 겹치는 일도 없음 | ✅ |
| **Steam 게임·Big Picture 중 자동 전환**: Steam(비Steam 항목 포함)으로 게임을 띄우거나 Big Picture가 앞에 있으면 그 동안만 실제 패드를 모든 앱에서 숨겨 게임이 Steam Input 가상 패드 하나만 보게 함(입력이 두 곳에서 들어가는 문제 방지). 게임이나 Big Picture가 끝나면 몇 초 안에 직접 읽기 상태로 복귀 | ✅ |
| 숨김 모드 선택(`[hidhide] mode`): `inverse`(기본, 위) / `always`(모든 앱에서 숨김, Steam 게임은 Steam Input 가상 패드만 보임; 예외 앱은 `direct_apps`) / `auto` / `never` | ✅ |
| 패드별 펌웨어 진동(햅틱) 켜기/끄기, 펌웨어 백버튼 매핑 해제·종료 시 원복 | ✅ |
| 자이로 마우스: 데스크톱에서 자이로로 포인터 이동 (선택). 포인터가 흐르면 기기를 내려놓고 트레이 → 자이로 마우스 → 보정. Steam 자이로와는 별개이며, Steam 자이로는 Steam에서 설정하고 이 설정의 영향을 받지 않음 | ✅ |
| 왼쪽/오른쪽 컨트롤러의 배터리 잔량을 트레이 메뉴와 툴팁에 표시 | ✅ |
| 로그온 자동 시작, 트레이 아이콘, 컨트롤러가 없으면 아무것도 하지 않음, 종료 시 펌웨어·장치 원복 | ✅ |
| **스틱 조명 색상을 Windows 동적 조명으로 제어** (설정 → 개인 설정 → 동적 조명 → "3D One Controllers"). 처음에는 원래 색 그대로이며, 움직이는 효과(숨쉬기, 무지개, 웨이브, 휠)는 컨트롤러에 내장된 비슷한 효과로 표시. 트레이 → 조명 → "기본 색상 복원"으로 원래 색 복원, 같은 메뉴에서 끌 수 있음 | ✅ |
| **Steam 트랙패드 햅틱**(틱, 클릭)을 컨트롤러 진동으로 전달 (트레이 → 햅틱) | ✅ |
| 마우스 모드의 오른쪽 패드: 길게 누르기 = 오른쪽 클릭 (트레이 → 오른쪽 패드) | ✅ |
| **시스템 버튼 정리** (트레이 → 시스템 버튼): abxylute 버튼이 3D Zone이나 Xbox Game Bar를 여는 것, 설정 버튼이 사이드바를 여는 것을 각각 끌 수 있음. 제조사 서비스는 OnePad가 실행되는 동안만 멈춤. 사이드바를 끄면 백그라운드에만 있는 제조사 설정 앱도 닫으므로 전원 연결 시 실행 모드 자동 전환도 하지 않음. 성능 오버레이가 화면에 있으면 앱은 그대로 두고 사이드바만 숨김. 같은 메뉴에서 Steam에서의 두 버튼을 서로 바꿀 수 있음(설정 = Steam 버튼, abxylute = ...), Steam Deck과 같은 위치 | ✅ |
| AstraDepth3D의 녹색/주황색 점을 눈 위치가 맞지 않을 때만 표시(기본값), 항상 표시 또는 숨김 (트레이 → 3D 표시 점) | ✅ |
| Azahar(3DS 에뮬레이터) 교착 우회 실행기 + Steam 라이브러리 등록 | ✅ |
| 같은 문제가 있는 다른 SDL 프로그램용 실행기 `sdl-launch.exe` ([설정](#설정) 참고) | ✅ |
| 선택: 가상 Steam Deck 컨트롤러를 Steam 실행 중에만 연결 (트레이 → "Steam 실행 중에만 연결", 기본 꺼짐). Steam 밖의 게임이 컨트롤러를 두 개로 보지 않음 | ✅ |
| 3D One 단축키(선택, AutoHotkey v2 자동 설치): ① **Ctrl+F4 차단**: AstraDepth3D가 Ctrl+F4를 전역 종료 단축키로 잡아 두는데 geo-11 같은 3D 픽스 도구의 단축키와 겹치면 게임 중 앱이 꺼지므로 Ctrl+F4를 먼저 선점해 차단(다른 프로그램도 이 키를 받지 못하므로, geo-11에서 이 키를 쓰는 기능은 `d3dxdm.ini`에서 다른 키로 바꿀 것) ② **Alt 키 변경**(한국어 설치에서는 기본 켜짐): 오른쪽 Alt = 한/영 전환, 왼쪽 Alt+Shift = Alt+Tab (`%LOCALAPPDATA%\3D-One-Hotkeys\hotkeys.ini`의 `alt_keys=1`) | ✅ |
| L5 / R5 백버튼 | ✖ 하드웨어에 없음 |
| 트랙패드 물리 클릭·압력 클릭 | ✖ 탭으로 대체 |
| Steam 없이 Steam Deck 기능(Steam의 트랙볼·자이로 조준) | ✖ Steam Input이 필요 |

### 설치

1. [Releases](https://github.com/nautymac/OnePad/releases)에서 `OnePad-Setup-x.y.z.exe`를 받아 실행합니다(관리자 권한 요청). 설치 중 HidHide, usbip-win2, (선택) AutoHotkey v2, Azahar를 각 공식 릴리스에서 내려받습니다.
   - 내려받은 파일은 설치기 옆 `installer\` 폴더에 보관되므로 다음 설치부터는 다시 받지 않습니다. 이 폴더에 설치 파일을 미리 넣어 두면 인터넷 없이 설치됩니다(파일 이름의 버전이 달라도 됩니다. 예: `HidHide_*_x64.exe`, `USBip-*-x64.exe`, `AutoHotkey_*_setup.exe`, `azahar-windows-msys2-*.zip`).
   - 검증된 버전을 먼저 받고, 그 버전이 더 이상 없으면 각 프로젝트의 최신 릴리스를 대신 받습니다.
2. 재부팅합니다. HidHide 필터는 재부팅 뒤에 Xbox 입력 스택에 붙습니다.
3. Steam → 설정 → 컨트롤러에 **Steam Deck 컨트롤러 하나만** 보이면 정상입니다. 3D One이 같이 보이면 Steam을 한 번 재시작하세요.
4. Steam을 관리자 권한으로 실행하지 마세요(Steam Input이 깨집니다).

요구 사항: Windows 11, abxylute 3D One(컨트롤러 VID 2993 / PID 0012), Steam. 나머지는 설치기가 내려받습니다.

### 어떻게 동작하나

```
3D One 컨트롤러 (USB 복합 장치)
 ├─ XInput (Xbox 360)  ──HidHide로 숨김──▶ (Steam/게임에는 안 보임)
 └─ 벤더 HID (패드 좌표, 백버튼, IMU, 125 Hz) ──▶ onepad.exe
                                                  ├─ Steam 게임/Steam 창이 앞: 가상 Steam Deck 프레임 (USB/IP → usbip-win2)
                                                  └─ 그 외: 마우스 이동·클릭·스크롤·키 입력
```

- `onepad.exe` 안에 USB/IP 장치 서버가 있고, usbip-win2(서명된 드라이버)가 그것을 로컬 USB 장치로 꽂습니다. Steam은 이 장치를 Steam Deck(Neptune)으로 인식해 점유하고 설정을 보냅니다.
- 라우팅은 앞 창으로 결정합니다. Steam 게임(오버레이가 붙은 프로세스)이나 Steam 클라이언트 창이면 Steam, 아니면 OnePad가 처리합니다.
- HidHide는 실제 Xbox 패드 노드를 숨깁니다. 평소에는 Steam에서만, Steam 게임이 실행 중이거나 Big Picture가 앞에 있는 동안에는 OnePad를 뺀 모든 앱에서 숨깁니다(끝나고 몇 초 뒤 다른 앱이 다시 패드를 읽을 수 있음). Steam은 실제 패드가 보이면 1초 안에 잡고 놓지 않으므로 Steam에게는 한순간도 보이지 않아야 합니다. Steam에 컨트롤러가 두 개로 보이면 Steam을 한 번 재시작하세요.
- 펌웨어 제어(터치패드 모드, 햅틱, 백버튼 매핑)는 기기에 들어 있는 벤더 SDK(`sapjoyapis.dll`, Gear 설정 앱의 것)를 그대로 호출합니다.

### 설정

`%LOCALAPPDATA%\OnePad\onepad.ini`. 자주 쓰는 항목(패드 모드, 민감도, 스크롤 속도, 햅틱, 자이로, Deck 에뮬 켜기/끄기)은 트레이 메뉴에서 바꿀 수 있습니다.
- 언어: 트레이 → **Language / 언어**(자동 / English / 한국어). ini에서는 `[general] language=auto | en | ko`. `auto`는 Windows 표시 언어를 따르며(한국어면 한국어, 그 밖은 영어), `onepad.ini`의 주석도 같은 언어로 바뀝니다.
- 기본 `[hidhide] mode=inverse`에서는 Steam을 거치지 않는 모든 프로그램이 실제 패드를 직접 읽으므로 따로 등록할 것이 없습니다. 지연이 중요한 에뮬레이터(Ryujinx 등)는 **Steam 밖에서 바로가기로 실행**하면 가장 빠릅니다. Steam에서 띄우면 Steam Input의 가상 패드를 거치므로 지연이 조금 늘고, 그래도 Steam에서 띄우고 싶다면 그 게임의 Steam 입력을 끄세요(라이브러리 → 게임 → 관리 → 컨트롤러 설정).
- **Steam 데스크톱 레이아웃**: 기본적으로 데스크톱은 OnePad가 처리하고 Steam은 Steam 창과 게임에서만 컨트롤러를 받으므로, Steam → 설정 → 컨트롤러 → 데스크톱 레이아웃은 다른 곳에서 동작하지 않습니다. 트레이 → "데스크톱에서도 Steam 데스크톱 레이아웃 사용"(`[deck] pads_to_steam=always`, `buttons_to_steam=always`)을 켜면 Steam이 실행 중인 동안 어디서나 그 레이아웃을 씁니다. 이때 입력이 두 번 들어가지 않도록 실제 패드를 모든 앱에서 숨기므로, Steam 밖에서 띄운 게임은 게임패드 대신 데스크톱 레이아웃을 받습니다. 그런 게임은 Steam에 추가하거나 `direct_apps`에 적으세요. Steam이 조작할 수 없는 관리자 권한 창 앞에서는 OnePad의 마우스가 대신 동작합니다.
- **시작할 때 멈추는 에뮬레이터/게임** (창 없이 프로세스만 남음, SDL이 가상 Deck을 열 때 생기는 교착): `C:\Program Files\OnePad\bin\sdl-launch.exe`로 실행합니다. 프로그램의 .exe를 이 파일 위에 끌어다 놓거나, Steam → 게임 → 속성 → 시작 옵션에 `"C:\Program Files\OnePad\bin\sdl-launch.exe" %command%`를 넣으세요.
- `mode=always`(모든 앱에서 숨김)나 Steam 데스크톱 레이아웃을 쓸 때만 `direct_apps=D:\Ryujinx\Ryujinx.exe`처럼 예외 앱을 적습니다(여러 개는 `;`, OnePad 재시작 필요).
전체 키 설명은 [docs/설계-설정.md](docs/설계-설정.md), 재설치 절차와 함정 모음은 [docs/재설치-가이드.md](docs/재설치-가이드.md)에 있습니다.

### 변경 내역

**1.1.3** (2026-12-12)
- **Steam 게임에서 패드가 아예 듣지 않던 문제 수정.** 가상 Steam Deck 연결(usbip)이 끊겼다가 다시 붙으면, OnePad가 Steam이 컨트롤러를 다시 잡은 것을 알아채지 못했습니다. 그래서 Steam 게임이 앞에 있어도 입력을 Steam으로 넘기지 않았고, 실제 패드는 게임 중이라 숨겨져 있어서 게임에 입력이 하나도 들어가지 않았습니다. 이제 가상 컨트롤러가 빠질 때마다 이전 상태를 지우므로, 다시 붙으면 바로 Steam으로 넘어갑니다. 1.1.2에서는 OnePad를 다시 시작하면 풀렸습니다.

**1.1.2** (2026-11-22)
- 제3자 고지 추가: Steam Deck 디스크립터와 feature report 스텁이 따르는 [HIDMaestro](https://github.com/hifihedgehog/HIDMaestro)의 MIT 저작권·허가 고지를 저장소(`THIRD-PARTY-NOTICES.txt`)와 설치 폴더에 넣었습니다. 기능 변경은 없습니다.

**1.1.1** (2026-11-20)
- **Steam 게임 중 입력이 두 곳에서 들어가던 문제 수정.** 역방향 모드에서는 Steam으로 띄운 게임이 실제 패드와 Steam Input 가상 패드를 둘 다 봐서 캐릭터가 둘 선택되는 식으로 겹쳤습니다. 이제 Steam이 게임(비Steam 항목 포함)을 실행하는 동안만 실제 패드를 모든 앱에서 숨기고, 게임이 끝나면 몇 초 안에 직접 읽기 상태로 돌아옵니다.
- HidHide 앱 목록을 실제 목록 기준으로 맞추고 드라이브 문자를 대문자로 정규화합니다(HidHide는 `d:\...`처럼 소문자 드라이브 경로를 조용히 무시합니다).
- `direct_apps` 기본값을 비웠습니다. Steam에서 띄우는 에뮬레이터를 여기에 넣으면 다시 입력이 겹칩니다.

**1.1.0** (2026-11-19)
- **Steam 밖 게임·에뮬레이터는 실제 Xbox 패드를 직접 읽습니다.** HidHide 역방향 모드(`[hidhide] mode=inverse`)가 기본값이 되어 실제 패드를 Steam에서만 숨깁니다. Steam을 거치지 않으므로 버튼 입력 지연이 줄고, 앱별로 등록할 것도 없습니다.
- **입력 지연 감소**: 컨트롤러 리포트가 도착하는 즉시 가상 Steam Deck 컨트롤러로 넘깁니다(기존 4 ms 주기 대기 제거). usbip는 `--receive-mode low-latency`로 연결합니다.
- `mode=always`를 쓰는 경우를 위해 예외 앱 목록 `[hidhide] direct_apps`를 추가했습니다.
- 1.0.0에서 올리는 경우: 기존 `%LOCALAPPDATA%\OnePad\onepad.ini`는 그대로 유지됩니다. `[hidhide] mode=inverse`로 바꾸고 `[deck] attach_args` 끝에 `--receive-mode low-latency`를 붙이거나, 설정 파일을 지우고 다시 설치하면 새 기본값이 적용됩니다.

**1.0.0** (2026-11-06) — 첫 공개 버전.

### 빌드

LLVM-MinGW(`winget install MartinStorsjo.LLVM-MinGW.UCRT`) → `build.ps1`. 설치 파일은 Inno Setup 6 → `ISCC.exe installer\OnePad-Setup.iss`. 빌드 전 실행 중인 `onepad.exe --stop`이 필요합니다.

---

## English

### Purpose

OnePad makes the controller built into the abxylute 3D One handheld (two trackpads, two back buttons L4/R4, gyro) behave **as close to a Steam Deck controller as possible**. The goal is convenience.
Inside Steam, Steam Input sees a genuine Steam Deck controller, so trackpads, gyro and grips can be mapped per game in the Steam controller configurator.
Outside Steam (desktop, ordinary programs) the trackpads act as a mouse and the grips as mouse buttons. No virtual-gamepad emulator (ViGEm etc.) is involved.

### How it differs from a real Steam Deck / Steam Controller (please read)

- **There are no L5 / R5 grips.** The 3D One has one back button per side, exposed as L4 / R4. Anything bound to L5 / R5 in Steam will never fire.
- **The trackpads have no physical click.** OnePad therefore turns a **short tap into a trackpad click**. Whatever you bind to "trackpad click" in Steam fires on a tap, and a double tap is a double click. Resting or moving a finger is only a "touch", not a click, and there is no pressure click.
- Everything else (buttons, sticks, triggers, trackpad touch and movement, gyro, Steam/QAM buttons) behaves like a Steam Deck controller.

### Terms and examples

- **Back buttons (L4, R4)**: the two buttons on the back of the 3D One. Left is L4, right is R4, and Steam sees them as the Steam Deck's L4 / R4 (the firmware calls them M1/M2).
  - Example: in Steam's Azahar configuration L4 = Tab → pressing L4 in Azahar sends Tab.
  - Example: on the desktop L4 = left click, R4 = right click (`action=mouse:left` / `mouse:right` under `[grip.left]` / `[grip.right]` in onepad.ini). Key combos such as `key:ALT+TAB` work too.
- **Pad modes "mouse / scroll / dpad"**: OnePad reads the pad coordinates and translates them itself. Default: right pad = mouse, left pad = scroll.
- **Pad modes "firmware: …"**: the pad is handled by the **controller firmware** instead of OnePad, exactly as the Gear settings app offers.
  - firmware: touchpad — appears as a Windows precision touchpad (two-finger scroll and other Windows gestures, haptics while moving). OnePad's tap-click and sensitivity do not apply.
  - firmware: wheel — appears as a mouse wheel.
  - firmware: left stick / right stick — appears as an Xbox stick. Example: use the right pad as an aiming stick in a game launched without Steam.
- **Shift**: the pad mode used **only while** a back button set to `action=modeshift` (L4 or R4) is held, like the Shift key on a keyboard.
  - Example: right pad is mouse normally and scroll in shift mode → it scrolls only while R4 is held. Unused with the default setup (back buttons = mouse clicks).

### What works

| Feature | Status |
|---|---|
| Steam recognizes the 3D One as a **Steam Deck controller** (virtual USB device over USB/IP, 28DE:1205) | ✅ |
| In Steam games and the Steam client every input (buttons, sticks, triggers, trackpads, L4/R4 grips, gyro) follows the Steam Input configuration | ✅ |
| Trackpad **tap = trackpad click**, double tap = double click (inside and outside Steam) | ✅ |
| Desktop / non-Steam apps: right pad = mouse pointer, left pad = scroll wheel, tap = left click; sensitivity, scroll speed and axis flip are configurable | ✅ |
| Desktop: left grip = left click, right grip = right click (configurable: key combos, mode shift, gyro hold) | ✅ |
| Optional: **Steam's own desktop layout on the whole desktop** instead of OnePad's mouse/scroll (tray → "Use Steam's desktop layout on the whole desktop", off by default, see [Configuration](#configuration)) | ✅ |
| **Real Xbox pad hidden from Steam only** (HidHide inverse mode, default): Steam sees exactly one Steam Deck controller, while every other game, emulator and program reads the real Xbox pad **directly** → lowest input latency with nothing to configure per app, and Steam can never adopt the real pad as player 2 | ✅ |
| **Automatic switch while a Steam game runs or Big Picture is in front**: when a game (including a non-Steam shortcut) is launched through Steam, or Big Picture is open in front, the real pad is hidden from every app for the duration so the game sees only Steam Input's virtual pad (no double input); a few seconds after the game or Big Picture is closed the direct-read state returns | ✅ |
| Hiding mode (`[hidhide] mode`): `inverse` (default, above) / `always` (hidden from every app; Steam games see only Steam Input's virtual pad; exceptions via `direct_apps`) / `auto` / `never` | ✅ |
| Per-pad firmware haptics on/off; firmware grip mapping unmapped while running and restored on exit | ✅ |
| Gyro mouse: the gyro moves the pointer on the desktop (optional). If the pointer drifts: put the device down, tray → Gyro Mouse → Calibrate. This is not Steam's gyro, which is set up in Steam and not affected by these settings | ✅ |
| Battery level of the left and the right controller half in the tray menu and tooltip | ✅ |
| Starts at logon, tray icon, does nothing when the controller is absent, restores firmware and device nodes on exit | ✅ |
| **Colour of the stick lights set by Windows Dynamic Lighting** (Settings → Personalization → Dynamic Lighting → "3D One Controllers"). They keep their own colour until you choose another; breathing, rainbow, wave and wheel are shown with the controller's own version of the effect. Tray → Lights → "Restore default colour" brings the original back; the same menu switches it off | ✅ |
| **Steam's trackpad haptics** (ticks and clicks) passed on to the controller's vibration (tray → Haptics) | ✅ |
| Right pad in mouse mode: long press = right click (tray → Right pad) | ✅ |
| **System buttons** (tray → System Buttons): the abxylute button can be kept from opening 3D Zone or the Xbox Game Bar, the settings button from opening the sidebar. The maker's service is paused only while OnePad runs. With the sidebar off, the maker's settings app is also closed when it only sits in the background, so it cannot switch the power mode when you plug in; with its performance overlay on screen it is left running and only the sidebar is hidden. In the same menu the two buttons can swap places in Steam (settings = Steam button, abxylute = ...), as on a Steam Deck | ✅ |
| AstraDepth3D's green/orange dot only while your eyes are out of position (default), always, or never (tray → 3D Indicator Dot) | ✅ |
| Deadlock-free launcher for Azahar (3DS emulator) and registration in the Steam library | ✅ |
| `sdl-launch.exe`: the same launcher for any other SDL program with that problem (see [Configuration](#configuration)) | ✅ |
| Optional: virtual Steam Deck controller connected only while Steam runs (tray → "Connect only while Steam is running", off by default), so games outside Steam do not see two controllers | ✅ |
| Optional 3D One hotkeys (installs AutoHotkey v2 automatically): ① **Ctrl+F4 guard**: AstraDepth3D registers Ctrl+F4 as its global quit hotkey, which collides with hotkeys of 3D-fix tools such as geo-11 and kills the app mid-game, so Ctrl+F4 is pre-empted and blocked (no program receives it any more; give a geo-11 function on that key another one in `d3dxdm.ini`) ② **Alt key changes**, off by default: Right Alt = Korean/English input toggle, Left Alt+Shift = Alt+Tab (`alt_keys=1` in `%LOCALAPPDATA%\3D-One-Hotkeys\hotkeys.ini`) | ✅ |
| L5 / R5 grips | ✖ not present on the hardware |
| Physical or pressure trackpad click | ✖ replaced by tap |
| Steam Deck features without Steam (Steam's trackball / gyro aim) | ✖ needs Steam Input itself |

### Install

1. Download `OnePad-Setup-x.y.z.exe` from [Releases](https://github.com/nautymac/OnePad/releases) and run it (asks for administrator rights). The installer downloads HidHide, usbip-win2, optional AutoHotkey v2 and Azahar from their official releases.
   - Downloads are kept in an `installer\` folder next to the setup, so later installs do not fetch them again. Put the files there yourself for an offline install (any version is accepted: `HidHide_*_x64.exe`, `USBip-*-x64.exe`, `AutoHotkey_*_setup.exe`, `azahar-windows-msys2-*.zip`).
   - The tested versions are fetched first; if one has been removed, the newest release of that project is used instead.
2. Reboot. The HidHide filter attaches to the Xbox input stack only after a reboot.
3. Steam → Settings → Controller should list **only one Steam Deck controller**. If the 3D One shows up as well, restart Steam once.
4. Never run Steam as administrator (it breaks Steam Input).

Requirements: Windows 11, abxylute 3D One (controller VID 2993 / PID 0012), Steam. Everything else is downloaded by the installer.

### How it works

```
3D One controller (USB composite device)
 ├─ XInput (Xbox 360)  ──hidden by HidHide──▶ (invisible to Steam and games)
 └─ vendor HID (pad coordinates, grips, IMU, 125 Hz) ──▶ onepad.exe
                                                        ├─ Steam game / Steam window in front: virtual Steam Deck frames (USB/IP → usbip-win2)
                                                        └─ otherwise: mouse movement, clicks, scroll, key input
```

- `onepad.exe` contains a USB/IP device server; usbip-win2 (signed driver) attaches it as a local USB device. Steam recognizes it as a Steam Deck (Neptune), claims it and sends its settings.
- Routing is decided by the foreground window: a Steam game (a process with the Steam overlay) or the Steam client → Steam; anything else → OnePad.
- HidHide hides the real Xbox pad's device nodes: normally from Steam only, and from every app but OnePad while a Steam game runs or Big Picture is in front (a few seconds after that ends, other apps can read the pad again). Steam adopts the real pad within a second of seeing it and never lets go, so it must stay hidden from Steam at every moment. If Steam ever lists two controllers, restart Steam once.
- Firmware control (trackpad mode, haptics, grip mapping) goes through the vendor SDK that ships on the device (`sapjoyapis.dll` from the Gear settings app).

### Configuration

`%LOCALAPPDATA%\OnePad\onepad.ini`. The tray menu covers the common options (pad modes, sensitivity, scroll speed, haptics, gyro, Deck emulation on/off).
- Language: tray → **Language / 언어** (auto / English / 한국어), or `[general] language=auto | en | ko` in the ini. `auto` follows the Windows display language (Korean → Korean, anything else → English). The comments in `onepad.ini` switch with it, so the file documents every key in your language.
- With the default `[hidhide] mode=inverse` every program outside Steam reads the real pad directly, so nothing needs registering. Latency-sensitive emulators (Ryujinx etc.) are fastest when **launched outside Steam** from their own shortcut. Launching them from Steam routes input through Steam Input's virtual pad (a little slower); if you still want that, disable Steam Input for that game (library → game → Manage → Controller settings).
- **Steam's desktop layout**: by default OnePad drives the desktop and Steam gets the controller only in Steam's own windows and games, so the layout from Steam → Settings → Controller → Desktop Layout does nothing elsewhere. Tick tray → "Use Steam's desktop layout on the whole desktop" (`[deck] pads_to_steam=always`, `buttons_to_steam=always`) to use it everywhere while Steam runs. Then the real pad is hidden from every app so nothing reacts twice, which means a game started outside Steam gets the desktop layout instead of a gamepad: add it to Steam, or list it in `direct_apps`. In front of windows running as administrator, which Steam cannot control, OnePad's mouse takes over.
- **Emulators or games that hang at start** (a process without a window; SDL deadlocks when it opens the virtual Deck): start them through `C:\Program Files\OnePad\bin\sdl-launch.exe`. Drop the program's .exe onto it, or put `"C:\Program Files\OnePad\bin\sdl-launch.exe" %command%` into Steam → game → Properties → Launch Options.
- Only with `mode=always` (hidden from every app) or Steam's desktop layout do you list exceptions as `direct_apps=D:\Ryujinx\Ryujinx.exe` (separate several with `;`, restart OnePad).
Full key reference (Korean): [docs/설계-설정.md](docs/설계-설정.md). Reinstall guide and pitfalls (Korean): [docs/재설치-가이드.md](docs/재설치-가이드.md).

### Changelog

**1.1.3** (2026-12-12)
- **Fixed no pad input at all in Steam games.** When the virtual Steam Deck connection (usbip) dropped and came back, OnePad did not notice that Steam claimed the controller again. Input was then not handed to Steam even with a Steam game in front, while the real pad stayed hidden during the game, so the game got no input. The previous claim is now forgotten whenever the virtual controller is unplugged, so input goes to Steam again as soon as it is back. On 1.1.2, restarting OnePad cleared it.

**1.1.2** (2026-11-22)
- Third-party notice added: the MIT copyright and permission notice of [HIDMaestro](https://github.com/hifihedgehog/HIDMaestro), whose Steam Deck profile the descriptor and feature-report stubs follow, now ships in the repository (`THIRD-PARTY-NOTICES.txt`) and in the install folder. No functional change.

**1.1.1** (2026-11-20)
- **Fixed double input in Steam games.** In inverse mode a game launched through Steam saw both the real pad and Steam Input's virtual pad (e.g. two characters selected). The real pad is now hidden from every app only while Steam runs a game (non-Steam shortcuts included); the direct-read state returns a few seconds after the game exits.
- HidHide's application list is reconciled against its real contents and drive letters are upper-cased (HidHide silently ignores lower-case paths such as `d:\...`).
- `direct_apps` is empty by default; listing a Steam-launched emulator there brings the double input back.

**1.1.0** (2026-11-19)
- **Games and emulators outside Steam read the real Xbox pad directly.** HidHide inverse mode (`[hidhide] mode=inverse`) is now the default, hiding the real pad from Steam only. With no hop through Steam, button latency drops and nothing has to be registered per app.
- **Lower input latency**: controller reports are pushed to the virtual Steam Deck controller as soon as they arrive (the 4 ms pacing wait is gone), and usbip attaches with `--receive-mode low-latency`.
- New `[hidhide] direct_apps` exception list for those who keep `mode=always`.
- Upgrading from 1.0.0: your existing `%LOCALAPPDATA%\OnePad\onepad.ini` is kept. Set `[hidhide] mode=inverse` and append `--receive-mode low-latency` to `[deck] attach_args`, or delete the file and reinstall to get the new defaults.

**1.0.0** (2026-11-06) — first public release.

### Build

LLVM-MinGW (`winget install MartinStorsjo.LLVM-MinGW.UCRT`) → `build.ps1`. Installer: Inno Setup 6 → `ISCC.exe installer\OnePad-Setup.iss`. Stop a running instance first with `onepad.exe --stop`.

---

## License / 라이선스

MIT for OnePad itself. HidHide (BSD-3), usbip-win2 (GPL-3), AutoHotkey (GPL-2) and Azahar (GPL-2) are downloaded at install time under their own licenses.
`sapjoyapis.dll` is the vendor SDK shipped on the 3D One and is not part of this repository (OnePad loads it from `C:\Program Files (x86)\Gear\Settings`).
The Steam Deck descriptor / feature-report stubs follow the Steam Deck profile of [HIDMaestro](https://github.com/hifihedgehog/HIDMaestro) (MIT, Copyright (c) 2026 HIDMaestro Contributors). Its full copyright and permission notice is in [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt), which the installer also places in the install folder.
