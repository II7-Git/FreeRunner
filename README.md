# FreeRunner

**뉴욕풍 옥상을 달리는 3인칭 파쿠르 타임어택 게임** — Unreal Engine 5.9 · C++ · 싱글플레이

![도시 전경](Docs/Images/hero_city.jpg)

> **English summary** — FreeRunner is a third-person rooftop parkour time-attack game built solo in about four weeks
> on Unreal Engine 5.9, on top of Epic's Game Animation Sample (motion matching). I wrote the movement, game loop,
> presentation and level-generation pipeline in C++ and editor Python, and worked with Claude Code (an AI coding agent)
> under explicit rules: design approval before code, automated build verification, and every gameplay change checked in
> Play-In-Editor through scripted input and measured numbers. This README focuses on how that collaboration worked and
> which engineering problems it solved.

<!-- 플레이 영상: 추가 예정 -->
> 🎬 **플레이 영상** — 준비 중

---

## 목차
1. [한눈에 보기](#한눈에-보기)
2. [게임 소개](#게임-소개)
3. [주요 기능과 구현](#주요-기능과-구현)
4. [아키텍처](#아키텍처)
5. [AI와 함께 개발한 방식](#ai와-함께-개발한-방식)
6. [검증: 빌드 게이트와 PIE 회귀 테스트](#검증-빌드-게이트와-pie-회귀-테스트)
7. [최적화 사례](#최적화-사례)
8. [문제 해결 사례](#문제-해결-사례)
9. [AI 협업에서 배운 것](#ai-협업에서-배운-것)
10. [빌드와 실행](#빌드와-실행)
11. [크레딧](#크레딧)

---

## 한눈에 보기

| 항목 | 내용 |
|---|---|
| 기간 | 2026-11-26 ~ 2026-12-21 (약 4주), 1인 개발 + Claude Code |
| 엔진 | Unreal Engine 5.9 (GASP 5.8로 시작해 업그레이드) |
| C++ | 73개 파일, 약 14,600줄 (`Source/FreeRunner/`) |
| 에디터 자동화 | Python 약 6,000줄 (`Tools/` — 맵·UI·이펙트·사운드·데이터 에셋 생성, PIE 점검) |
| 작업 단위 | 커밋 약 180개, PR 70개 (feature → dev → main) |
| 기반 | Epic **Game Animation Sample** — 모션 매칭(PoseSearch) · Chooser · Traversal |

**한 줄 요약:** 샘플의 애니메이션 시스템 위에 파쿠르 이동(벽 달리기·벽 오르기·벽 차고 점프·슬라이딩 등), 게임 루프(시간·점수·낙하·리스폰·기록), 연출(만화 컷·히트스톱·카메라·시작/엔딩), 그리고 **스크립트로 다시 만들 수 있는 3구역 도시 코스**를 직접 만들었다.

---

## 게임 소개

출발 옥상에서 시작해 **할렘(줄집) → 상점 지구(브로드웨이 대각선) → 고층 빌딩**을 지나 100m 높이 헬기장의 **빛 기둥**에 닿으면 도착이다.

- 거리로 떨어지면 슬로모션 랙돌 연출 후 마지막으로 밟은 옥상에서 다시 시작하고, 기록에 **+10초**.
- 코스 곳곳의 보너스 구슬은 **-3초**.
- 최종 점수 = **시간 점수**(기준 480초보다 빠른 만큼) + **파쿠르 점수**(장애물마다 동작 점수 × 콤보 배율). 시간만으로는 장애물을 넘는 이점이 없어서 점수제를 넣었다.

| 조작 | 키보드 / 패드 |
|---|---|
| 이동 / 시점 | WASD / 마우스 · 왼쪽·오른쪽 스틱 |
| 질주 | Left Shift · LB |
| 점프 · 파쿠르 | Space · A |
| 웅크리기 · 슬라이딩 | C · B |
| 재시작 | R |
| 일시정지 | Esc · P · Start |

---

## 주요 기능과 구현

### 1. 파쿠르 이동 — `UFRCharacterMovementComponent`

<table><tr>
<td><img src="Docs/Images/wallrun.jpg" alt="벽 달리기"></td>
<td><img src="Docs/Images/ledge_catch.jpg" alt="벽 오르기 후 가장자리 잡기"></td>
</tr><tr>
<td align="center">벽 달리기 (발 리본 이펙트)</td>
<td align="center">벽 타고 오르기 → 샘플 가장자리 잡기로 이어짐</td>
</tr></table>

샘플 캐릭터의 `CharacterMovementComponent`를 C++로 상속해 샘플에 없는 동작을 넣었다.

- **벽 동작 진입 판정 하나로 세 동작을 나눈다.** 카메라 방향과 벽 정면 사이 각도가 0~35도면 벽 타고 오르기, 35~110도면 카메라가 향한 쪽으로 벽 달리기, 그 이상(벽을 등짐)이면 아무것도 하지 않는다. 공중에서는 벽에 닿으면 자동, 땅에서는 점프 키.
- **같은 벽 재진입 방지:** 건물 본체·지붕 캡·난간이 서로 다른 액터라 액터 비교만으로는 오르기 실패 후 위아래 액터에 계속 다시 붙었다. 법선 내적 0.98 이상 + 면 거리 30cm 이내를 "같은 면"으로 판정해 해결했다.
- **벽 오르기 → 샘플 Traversal 연결:** 매 프레임 손 높이에서 벽이 끝났는지 보고, 윗면이 Traversal 블록이면 BP 이벤트로 샘플의 가장자리 잡기 몽타주에 넘긴다. 샘플이 올라서지 못하는 경우(얇은 난간 + 뒤에 낮은 지붕)는 C++ 보조 올라서기로 처리한다.
- **벽 달리기 / 벽 차고 점프:** 1초 동안 벽 중력 500으로 진입 속도 유지. 연속 벽 점프로 속도가 쌓이는 문제는 수평 속도 상한(840)으로 막았다.
- **슬라이딩:** 이동 모드는 Walking 그대로 두고 플래그 + `CalcVelocity`/`GetMaxSpeed` 재정의. 애니메이션은 복제한 Chooser에 MovementMode 열을 추가해 샘플의 슬라이딩 PoseSearch DB를 고른다.
- **손맛 보정:** 늦은 점프(코요테 0.12초), 이른 점프 버퍼(0.15초), 공중 조향(초당 180도, 출발 방향에서 30도까지), 벽 달리기 직후 0.15초 안 점프도 벽 차고 점프로 처리.

모든 수치는 `UPROPERTY(EditDefaultsOnly)`로 빼서 BP에서 튜닝하고, 바꿀 때마다 **PIE에서 거리를 재서** 결정했다. 예: 질주 점프 8.7m, 벽 달리기 질주 약 8m, 벽 오르기 300~400cm 성공 / 450cm 실패, 박차기를 쓰면 500cm 성공.

### 2. GASP 샘플 확장 — 원본은 건드리지 않고 감싸기

<table><tr>
<td><img src="Docs/Images/parapet_jump.jpg" alt="난간 박차기 점프"></td>
</tr><tr>
<td align="center">난간 박차기 점프 — 샘플 Vault 몽타주 도중 점프 입력을 가로채 앞으로 뛴다</td>
</tr></table>

- 샘플 BP·애님 BP·Chooser는 직접 고치지 않고 `/Game/FreeRunner/`로 **복제한 뒤 확장**했다. 샘플 에셋은 Git 밖이라 고치면 복구할 수 없기 때문이다.
- **난간 박차기:** 옥상 끝 난간에서는 샘플이 Vault를 골라 틈으로 떨어뜨린다. Vault 진행률 0.42~0.60 구간의 점프 입력을 C++에서 따로 받아 몽타주를 블렌드 없이 끊고, 샘플이 충돌·이동 모드를 되돌린 **다음 틱에** 발사한다(같은 틱이면 Walking 전환이 위쪽 속도를 지운다).
- **복제 Chooser 타입 오류:** 복제한 애님 BP는 원본의 자식 클래스가 아니라서, 샘플 Chooser를 그대로 부르면 PIE 내내 타입 오류가 쌓였다. 중첩 Chooser가 다른 에셋을 가리키면 그 에셋의 컨텍스트가 따로 검사된다는 것을 확인하고 연결된 Chooser 4개를 모두 복제·재지정해 0건으로 만들었다.

### 3. 점수 · 콤보

- 규칙은 `UFRScoreSet` 데이터 에셋(스크립트가 생성). 동작 9종(허들·볼트·맨틀·가장자리 잡기·박차기·벽 달리기·벽 차고 점프·덮인 슬라이딩·난간 박차기)에 점수, 2초 안에 이어 하면 +0.1배씩 최대 2배.
- **한 판에 (장애물, 동작) 짝마다 한 번만** 점수를 준다(`TSet`, 키 = 장애물 액터). 같은 곳을 반복해 점수를 쌓을 수 없다.
- 장애물 찾기: 벽 오르기에서 이어진 잡기는 오른 벽을, 나머지는 속도·몸 방향 앞을 세 높이에서 구 스윕. 처음엔 속도 방향만 써서 아주 작은 옆 속도로 엉뚱한 쪽을 훑는 버그가 있었다.

### 4. 손맛 연출 — 만화 컷 · 히트스톱 · 카메라

<table><tr>
<td><img src="Docs/Images/walljump_comic.jpg" alt="벽 차고 점프 순간의 만화 컷"></td>
</tr><tr>
<td align="center">벽 차고 점프 순간: 실사 화면이 0.35초 동안 인쇄 만화 한 컷으로 바뀐다 (포스터화 · 잉크 외곽선 · 망점 · 색판 어긋남)</td>
</tr></table>

- 이동 컴포넌트의 이벤트를 `UFRMovementFeedbackComponent`가 받아 효과음을 내고 **델리게이트 하나**(`OnMovementEvent`)로 다시 알리면, 이펙트(`UFRMovementFXComponent`)와 HUD 효과 글자(BOING!, WHAM! …)가 각자 구독한다. 이동 코드는 연출을 모른다.
- **만화 컷:** 후처리 머티리얼은 세기가 0보다 클 때만 블렌더블로 넣어 평소 비용이 0. TSR 업스케일 때문에 `SvPosition`으로 화면 비율을 계산하면 틀려서 `ViewportUV`와 씬 텍스처 버퍼 크기로 다시 계산했다.
- **히트스톱:** 전체 시간 배율을 0.05로 잠깐 낮춘다. 다른 시스템(낙하 슬로우)이 배율을 바꾸고 있으면 걸지 않고, 풀 때도 그 사이 바뀌었으면 건드리지 않는다. 기록은 게임 시간이라 히트스톱 동안 시계도 같이 멈춰 유불리가 없다.
- **연속 약화:** 벽 점프를 연달아 하면 매번 터지는 만화 컷이 피로해서, 1.6초 안 연속은 3번째마다만 그대로, 사이는 0.45배.
- **카메라:** 샘플 Gameplay Camera 결과 위에 `UFRCameraModifier`가 시야각·롤·착지 흔들림·뒤로 물리기를 덧입힌다. 벽에 막히면 구 스윕으로 즉시 당기고 풀리면 천천히 돌아간다.

### 5. 시작 · 엔딩 연출

<table><tr>
<td><img src="Docs/Images/ending_wide.jpg" alt="엔딩 원경"></td>
</tr><tr>
<td align="center">엔딩: 빛 기둥에 닿으면 캐릭터가 왔던 길을 돌아보고, 카메라가 반 바퀴 돌며 원경으로 빠진다</td>
</tr></table>

- **시작 숏 자동 선택:** 출발 지점마다 카메라 후보 각도를 돌려 보며 "카메라 자리가 비었는지 / 캐릭터 발·허리·머리가 가리지 않는지 / 걸어 들어올 길이 있는지 / 화면 왼쪽에서 들어오는지"를 트레이스로 점수화해 고른다. 직접 보고 준 피드백(벽만 비춤 → 1초만 보임 → 반대로 걸어와 돌아섬 → 비스듬히 와서 꺾임 …)을 여러 차례 반영하며 기준을 다듬었다.
- 타이틀 카메라에서 시작 숏으로 내려가는 비행은 직선을 기본으로, 건물에 막힐 때만 곡선으로 띄운다. 걷기 시작 시각은 "카메라가 멈추기 0.3초 전에 캐릭터가 화면에 들어오도록" 역산한다.

### 6. 레벨 파이프라인 — 설계도 → Python → 맵

| 설계도 (`Docs/Design/course_plan.html`) | 스크립트 (`Tools/LevelKit/build_course01.py`) | 결과 |
|---|---|---|
| 구역·블록·크로싱·높이 계획 | 표(미터 단위) → 건물 키트·오브젝트 키트 배치 | 건물 260여 채, 옥상 오브젝트 2,600여 개 |

- **맵은 손으로 고치지 않는다.** 배치를 바꾸려면 설계도 → 스크립트 표를 고쳐 다시 만든다. 그래서 "이 지붕 높이를 1.5m 낮추면 주변 경사로가 어떻게 되나"를 몇 초 만에 다시 만들어 볼 수 있다.
- **C++ 키트:** `AFRBuilding`(크기·지붕 높이·면별 난간만 정하면 본체 + Traversal 캡 + 난간 + 옥상 영역을 조립), `AFRRooftopProp`(실외기·물탱크·덕트·비계 등 20여 종, 판정 조각과 겉모습 메시 분리), `AFRElevator`.
- **검사 함수:** `check_harlem()` 등이 경사로 없는 1.5m 초과 단차, 크로싱 양 끝 높이 불일치, 34도 넘는 경사로를 맵을 만들기 전에 잡는다.
- **배경·거리:** City Sample 건물 126채와 가로수·가로등·횡단보도를 **PCG + 데이터 테이블**로 배치. 배경 옥상에 착지하면 패널티 없이 직전 옥상으로 돌려보낸다.
- 재질도 스크립트가 만든다: 월드 정렬 외벽 + HLSL 창문(가짜 방 내부 매핑, 불 켜진 창, 빗물 자국).

### 7. UI · 사운드

- 위젯 생김새·애니메이션은 `Tools/UI/build_run_ui.py`가 통째로 다시 만든다(WBP를 손으로 고치지 않음). 게임플레이 코드는 UI 헤더를 include하지 않고 델리게이트로만 알린다.
- 효과음·음악·이펙트·연출·점수 설정은 모두 **데이터 에셋 + 생성 스크립트**. 음악은 효과음이 날 때 잠깐 줄어들고(덕킹), 일시정지·낙하 때 저역 통과 필터로 먹먹해진다.

---

## 아키텍처

```mermaid
flowchart TD
    UI["UI<br/>AFRHUD · 위젯들"]
    subgraph Game["게임 계층"]
        CH["Character<br/>러너 · 피드백 · 이펙트 · 카메라"]
        MV["Movement<br/>UFRCharacterMovementComponent"]
        GP["Gameplay<br/>주행 · 기록 · 연출 서브시스템"]
        WD["World<br/>건물 · 오브젝트 · 엘리베이터 키트"]
    end
    CORE["Core<br/>데이터 에셋 타입 · 로그 · 음악 서브시스템"]
    UI --> Game
    Game --> CORE
    GP -. "델리게이트 (OnScoreAdded, OnPhaseChanged …)" .-> UI
    CH -. "OnMovementEvent" .-> UI
```

- **의존 방향은 한쪽으로만:** UI → 게임 계층 → Core. 하위 계층은 상위에 델리게이트로만 알린다.
- **서브시스템으로 게임 루프:** `UFRRunSubsystem`(주행 상태·시간·점수·리스폰), `UFRRecordSubsystem`(SaveGame 기록), `UFRPresentationSubsystem`(시작/엔딩 숏), `UFRMusicSubsystem`(교차 전환·덕킹).
- **데이터 주도:** 튜닝 값은 `UPrimaryDataAsset`(`DA_Score`, `DA_FX`, `DA_Sounds`, `DA_Presentation` …)에 두고, 그 내용은 `Tools/`의 표에서 생성한다. 데이터를 바꾼 기록이 코드 리뷰처럼 Git diff에 남는다.
- **성능 규칙:** 새 액터·컴포넌트는 Tick 꺼짐이 기본, 필요한 동안만 켠다(엘리베이터는 움직이는 동안만, 연출 카메라는 숏이 도는 동안만). Hot Path에서는 힙 할당 금지(멤버 스크래치 버퍼), 액터 목록은 `GetAllActorsOfClass` 대신 서브시스템 등록.

---

## AI와 함께 개발한 방식

이 프로젝트는 Claude Code(AI 코딩 에이전트)와 함께 만들었다. 핵심은 **"AI가 빨리 쓰게 하되, 무엇을 만들지와 맞는지는 사람이 정하고, 맞는지는 숫자로 확인한다"**였다.

### 역할 분담

| 사람 (나) | AI |
|---|---|
| 기획·게임 감각 판단 (손맛, 연출 톤, 난이도) | 엔진 소스·샘플 에셋 구조 조사 |
| 아키텍처 선택 승인 (선택지 2~3개 중 결정) | 설계 요약 작성 → 승인 후 C++·Python 구현 |
| 직접 플레이하며 피드백 ("벽만 비춘다", "좌우로 너무 멀리 간다") | 피드백을 수치·조건으로 번역해 고치고 PIE로 재측정 |
| 병합·배포 결정 | 빌드 검증, 포맷, 커밋, PR 작성 |

### 규칙을 문서로 고정한 것 — [`CLAUDE.md`](CLAUDE.md)

AI는 대화가 바뀌면 맥락을 잃는다. 그래서 지켜야 할 것을 저장소의 `CLAUDE.md`에 적어 매 대화가 같은 규칙으로 시작하게 했다.

- **설계 승인 게이트:** 구조가 바뀌는 작업은 바로 코드를 쓰지 않고 ① 클래스·데이터 배치 ② 공개 인터페이스 초안 ③ 성능 병목과 엣지 케이스를 먼저 요약해 승인받는다. 예: 점수 기능은 "장애물마다 한 번 / 콤보 배율 / 기준 시간 대비 / 최종 점수 순위" 네 가지를 내가 고른 뒤 구현했다.
- **코딩 표준:** `FR` 접두사, `TObjectPtr`/`TWeakObjectPtr`, `IsValid()`, 매직 넘버 금지, 존재하지 않는 엔진 API 추측 금지(엔진 소스에서 시그니처 확인).
- **엣지 케이스 체크리스트:** 동작 도중 끊김(낙하·리스폰) 시 이동 모드·충돌·카메라·타이머 원상복구, 중복 입력, 지연 콜백의 대상 재검증.
- **결정 기록:** 왜 그렇게 했는지와 측정값을 날짜와 함께 남겨, 다음 대화의 AI가 같은 실수를 반복하지 않게 했다. (예: "Python `Rotator`의 위치 인자 순서는 roll, pitch, yaw — 키워드로 넣는다")

### 에디터를 AI가 직접 다루기 — Unreal MCP

UE 5.9의 `ModelContextProtocol` 플러그인으로 AI가 에디터에 접속해 Python을 실행한다. 에디터 조작은 **실행 전 승인(목적·대상·변경 목록·되돌릴 수 있는지)** 을 받는다.

- 에셋 조사(BP 변수·그래프, Chooser 행, 몽타주 노티파이)를 추측 대신 직접 읽고 고친다.
- 맵·UI·이펙트·사운드 에셋을 스크립트로 생성한다(위 레벨 파이프라인).
- **PIE를 띄워 실제 입력으로 플레이**하고 결과를 숫자로 읽는다(아래 검증 섹션).

### Git 워크플로우

- `feature/* → dev → main`, 모든 변경은 PR. PR 본문에 "확인한 것 / 확인 못 한 것"을 나눠 적는다(에셋은 PR 화면에서 안 보이므로 PIE 측정 결과를 적음).
- GitHub 무료 비공개 저장소라 브랜치 보호를 못 써서 로컬 `pre-push` 훅이 `main`/`dev` 직접 푸시를 막는다.
- `git add -A` 금지 — 5GB가 넘는 샘플 에셋이 Git 밖에 있어 경로를 지정해 스테이징한다.

---

## 검증: 빌드 게이트와 PIE 회귀 테스트

AI가 쓴 코드는 "그럴듯하지만 틀린" 경우가 있다. 그래서 **완료 보고 전에 반드시 통과해야 하는 관문**을 단계별로 만들었다.

### 1단계 — 빌드 · 포맷

- **`ValidateBuild.bat`**: C++를 고치면 에디터 타깃을 빌드하고 결과 코드(성공 / 컴파일 에러 / 환경 문제 / Live Coding 켜짐)를 돌려준다. 에러면 첫 에러부터 고쳐 **최대 5회** 다시 빌드하고, 그래도 안 되면 멈추고 보고한다. 빌드를 통과시키려고 기능 코드를 지우거나 경고를 끄는 것은 금지.
- **`Tools/Lint/FormatCode.bat --check`**: clang-format(Epic 스타일) 일치 확인.

### 2단계 — PIE 자동 플레이 테스트

AI가 PIE를 띄우고 **Enhanced Input에 실제 입력을 주입**해 플레이한 뒤, 이동 모드·몽타주 이름·위치·HUD 글자를 매 프레임 읽어 판정한다.

- 연속 입력은 Slate pre-tick 콜백에서 매 틱 주입(한 번 넣으면 거의 움직이지 않았다).
- 예: "벽 달리기 L5 — 벽 달리기 0.5초마다 벽 차고 점프 3번 → 착지", "500cm 벽 — 박차기 없이 실패, 박차기로 성공".
- **코스 주행 자동 테스트 (2026-12-19):** 할렘 크로싱 20/20, 상점 11/11, 고층 19단계를 실제 입력으로 통과. 이때 저프레임(30fps 이하)에서만 가장자리 잡기가 실패하는 버그를 찾았다(→ 문제 해결 사례).
- **점수 기능 회귀 점검:** 9개 동작 모두 실제 입력으로 점수 확인 + 기존 기능(재시작 시 0점, 같은 장애물 다시 점수, 콤보 끊김, 보너스 -3초 반영, 이펙트·효과 글자·히트스톱·UI 소리) 영향 없음 확인.

### 3단계 — 전용 점검 스크립트

| 스크립트 | 잡아내는 것 |
|---|---|
| `Tools/UI/check_run_ui.py` | 위젯별 보임·글자·투명도, 메뉴 버튼을 실제 경로로 눌러 화면 전환 확인 |
| `Tools/FX/check_fx.py` | Niagara 시스템마다 입자 데이터를 덤프해 "모든 입자가 원점·기본 크기"인 고장 난 이미터를 찾음 → `repair()` |
| `Tools/LevelKit/check_respawn.py` | 옥상 꾸밈에 덮인 리스폰 지점 찾기(264곳 중 98곳) → PIE에서 떨어뜨려 안전한 자리에 리스폰되는지 확인 |
| `check_harlem()` 등 | 맵을 만들기 전에 단차·경사로·크로싱 높이 규칙 위반 |
| `Tools/LevelKit/ensure_ism_usage.py` | ISM 재질 사용 플래그 누락(재시작 직후·패키징에서만 회색으로 나오는 문제) |

### 4단계 — 애니메이션 점검 (발 미끄러짐)

새 동작을 넣거나 속도를 바꾸면 PIE에서 **디딤 발 속도 / 몸 속도(slip)** 를 잰다. 벽 달리기는 처음 Mixamo 모션이 2.6~3배속으로 재생돼 발이 헛돌았고, 샘플 질주 루프를 기울이고 미러링한 전용 모션으로 바꿔 slip 중앙값 0.17~0.37, 재생 속도 0.83~1.16으로 맞췄다.

### 측정 원칙

"고쳤다"가 아니라 **"전에는 X, 지금은 Y"** 로 보고한다. 측정할 수 없었던 것은 "확인 못 한 것"으로 따로 적는다(예: 콤보 최대 x2.0은 2초 안에 열 번 이어 하기 어려워 PIE로 재지 않음).

---

## 최적화 사례

모든 수치는 에디터 PIE에서 같은 장면을 켬/끔으로 비교한 값이다.

| 문제 | 원인 | 해결 | 결과 |
|---|---|---|---|
| START 누를 때 끊김 | 캐릭터 스폰(BP 구성·애님·외형 자식 액터)이 한 프레임에 몰림 | 타이틀 동안 빙의 없이 숨겨 미리 만들어 두고 START에 빙의만 | 프레임 48~59ms → 12~15ms, 시작 함수 7~9ms → 1.3~1.8ms |
| PIE 시작 직후 약 10번 끊김 | 가상 텍스처 풀이 모자라 에디터가 풀을 키울 때마다 VT를 전부 재생성 | 포맷별 풀 크기를 측정해 `DefaultEngine.ini`에 고정 | 재생성 0회 |
| 공원 쪽 프레임 하락 | 바람에 흔들리는 Nanite 나무(WPO)가 멀리서도 계산됨 | 40m 밖에서 WPO 끄기 | +3.7ms → +1.7ms |
| 액터 수 과다 | 옥상 오브젝트의 받침·다리 조각이 모두 자식 액터 | 판정이 필요 없는 조각은 오브젝트 하나의 ISM 충돌 인스턴스로 | 액터 7,402 → 5,295, 맵 64 → 59MB |
| 외벽 장식 비용 | 코니스·띠·창턱 약 24,000개 | 충돌 없는 ISM 3개로 묶음 | 장식 켬/끔 프레임 차이 없음 |
| 이펙트 비용 우려 | 버스트 11종 동시 | 엔진 풀(AutoRelease), 지속 이펙트는 컴포넌트 재사용 | 0.25초마다 11종을 띄워도 중앙값 16.6ms(없을 때 15.5~17.6) |
| 만화 컷 후처리 | 상시 후처리면 매 프레임 비용 | 세기가 0보다 클 때만 블렌더블 등록 | 켬 8.7ms / 끔 9.3ms (차이 없음) |
| 패키지에 데이터 누락 | C++ 기본값의 소프트 경로로만 읽는 데이터 에셋을 쿠커가 못 봄 | `DirectoriesToAlwaysCook`에 데이터 폴더 지정 | 패키지에 DA·이펙트·사운드 포함 확인 |
| 프로젝트 용량 | 안 쓰는 샘플·Fab 팩 | `/Game/FreeRunner`에서 의존을 따라간 집합 밖만 삭제 | 8.4GB 정리, 누락 참조 0 |

코드 점검: 프레임 중앙값 약 9.3ms 중 이 프로젝트 게임 스레드 코드는 1ms 이하. Hot Path(이동 물리 갱신, 매 프레임 트레이스)에서 힙 할당이 없는지 점검했고, 크기가 정해진 지역 배열은 `TInlineAllocator`를 쓴다.

---

## 문제 해결 사례

### Traversal이 캐릭터를 옆으로 2.5~4.2m 끌어당김
- **증상:** 늘린 블록에서 허들·맨틀·벽 오르기 끝 잡기 때 캐릭터가 옆으로 미끄러짐.
- **원인:** 샘플 `GetLedgeTransforms`가 짚을 지점을 "끝에서 최소 폭/2"로 제한하는데, 스케일한 블록에서는 스플라인 거리 함수와 길이의 단위가 달라 지점이 가장자리의 30~70% 범위로 몰렸다. Motion Warping이 그 지점으로 끌어당긴 것.
- **해결:** 샘플 블록의 자식 BP가 이 함수를 재정의해 월드 좌표(cm)로 계산. 자식이라 샘플의 형 변환·클래스 검사가 그대로 통과한다.
- **검증:** 허들·맨틀·난간 벽 오르기 모두 옆 이동 0.

### 오래 켠 에디터에서만 3m 벽 오르기 실패
- **증상:** 주행 테스트 중 할렘 비상계단·고층 T1에서 가장자리를 잡았다가 떨어짐. 에디터를 재시작하면 재현 안 됨.
- **원인:** `t.MaxFPS 20~60`으로 재현해 보니 30fps 이하에서 샘플 잡기 몽타주가 처음 몇 프레임에 캐릭터를 80cm 더 끌어내려, 몽타주가 가장자리 아래에서 끝났다.
- **해결:** 가장자리를 잡은 시각을 기억해 두고, 샘플이 끝났을 때 발이 가장자리보다 5~150cm 아래이고 그 벽에 붙어 있으면 보조 올라서기로 다시 올린다.
- **검증:** 재현이 안 되는 상태에서도 잡기 도중 캐릭터를 강제로 80cm 내려 일부러 실패를 만들어 6/6 회복.

### 리스폰 직후 누운 자세가 남음
- **원인:** 랙돌 동안 메시 컴포넌트가 몸을 따라 기울었고, 애님 그래프(Offset Root Bone 등)가 그 기운 상태를 월드 기준으로 기억했다.
- **해결:** 옥상으로 옮긴 **뒤에** 랙돌을 풀고(거리에서 충돌을 켜면 낙하 영역과 다시 겹침), `InitAnim(true)` + `ResetAnimInstanceDynamics`로 애님 인스턴스를 새로 시작.

### Niagara 모듈이 조용히 아무것도 하지 않음
- **원인:** Set Parameters 식에 `Particles.UniqueID`를 쓰면 모듈 전체가 오류 없이 무시되고, 새로 넣은 식이 컴파일 결과에 안 들어가는 경우도 있었다(편집기는 최신이라고 표시).
- **해결:** 난수는 `Particles.MaterialRandom` 기반으로, 식 갱신을 빌드 중 + 컴파일 후 두 번. 그래도 남는 것은 `check_fx.py`가 입자 데이터로 찾아 `repair()`.

### 패키지에서만 점수·이펙트·사운드가 빠짐
- **원인:** 데이터 에셋을 C++ 기본 소프트 경로로만 읽어 쿠커의 참조 탐색에 걸리지 않았다.
- **해결 · 검증:** 데이터 폴더를 항상 쿠킹하도록 지정 → 패키지 목록(utoc)에서 에셋 포함 확인, 실행 확인.

---

## AI 협업에서 배운 것

**AI가 틀린 것과 그걸 막은 장치**

- Python `unreal.Rotator`의 위치 인자 순서(roll, pitch, yaw)를 잘못 가정해 yaw 90이 pitch 90으로 들어가 목재 더미가 세워져 있었다 → 시그니처 확인 규칙 + 키워드 인자 사용을 문서에 남김.
- `gh pr merge --delete-branch`가 에디터가 켜진 상태에서 로컬 브랜치를 옛 dev로 바꿔 맵이 되돌아갔다 → 병합 절차를 문서로 고정하고 그 옵션을 금지.
- 기존 BP 그래프에 DSL 도구로 노드를 추가하자 다른 코멘트 박스가 사라졌다 → 기존 그래프는 노드 단위 도구만 쓰도록 기록.
- 오프스크린 캡처가 노출 적응이 없어 "조명이 너무 어둡다"고 잘못 판단할 뻔했다 → 판단은 실제 게임 뷰포트 캡처로.

**사람이 판단해야 했던 것**

- 손맛은 숫자로 정해지지 않는다. 공중 조향은 "더 자유롭게" → "좌우로 너무 멀리" 피드백으로 하루에 세 번 바뀌었고, 결국 최종 기준은 직접 해 본 느낌이었다.
- 연출 톤(실사 화면 + 순간 만화 컷), 레벨 밀도("너무 넓고 단순하다" → 할렘 v3), 점수제 도입 같은 방향은 내가 정하고, AI는 선택지와 장단점을 정리했다.

**결론:** AI는 조사·구현·반복 측정 속도를 크게 올려 줬지만, 그 속도가 의미 있으려면 **승인 게이트, 자동 빌드 검증, PIE 측정**처럼 틀린 결과를 빨리 걸러 내는 장치가 먼저 있어야 했다.

---

## 빌드와 실행

**필요한 것:** Unreal Engine 5.9, Visual Studio(C++ 게임 개발 워크로드, 필요한 구성 요소는 `.vsconfig`), Git LFS.

이 저장소는 **소스 코드와 직접 만든 에셋(`Content/FreeRunner/`, LFS)만** 추적한다. 샘플과 외부 팩은 용량 때문에 Git에 없으므로 에디터의 Fab 탭에서 같은 프로젝트에 설치해야 한다.

| 필수 | 용도 |
|---|---|
| Game Animation Sample (5.8 이상) | 캐릭터·애니메이션 기반 (`Content/` 대부분) |
| City Sample Buildings | 배경 건물, 외벽 텍스처 |
| Stylized Character Kit: Casual 01 | 캐릭터 외형 |
| Old Air Conditioner, Construction Site Vol.1, City Street Props | 옥상 오브젝트 메시 |
| DZ Sample Trees, Mega Street Props Pack, GrassMat | 거리·공원 꾸밈 |
| Whoosh Sound Effects Pack Lite, Free UI Soundpack, Free Music Starter Pack | 효과음·UI 소리·음악 |

```powershell
git clone https://github.com/II7-Git/FreeRunner.git
git config core.hooksPath Tools/Git/hooks   # main/dev 직접 푸시 방지 훅
.\ValidateBuild.bat                          # FreeRunnerEditor Win64 Development 빌드
```

- 팩을 설치한 뒤 에디터에서 `Tools/LevelKit/ensure_ism_usage.py`를 한 번 실행한다(외부 재질의 ISM 사용 플래그).
- 게임 맵: `/Game/FreeRunner/Maps/L_FR_Course01`
- 패키징: `Tools\Build\PackageGame.bat Shipping`

```
Source/FreeRunner/   Core · Character · Movement · Gameplay · World · UI
Tools/               LevelKit · UI · FX · Audio · Score · Presentation · Build · Lint · Git · MCP
Docs/                기획서 · 코스 설계도 · README 이미지
CLAUDE.md            AI 작업 규칙과 결정 기록
```

---

## 크레딧

- **Epic Games** — Unreal Engine, Game Animation Sample, City Sample Buildings
- **글꼴** — [Bangers](https://fonts.google.com/specimen/Bangers) (SIL Open Font License)
- **Fab 팩** — Stylized Character Kit: Casual 01, Construction Site Vol.1, City Street Props, Old Air Conditioner, DZ Sample Trees, Hove Audio *Whoosh Sound Effects Pack Lite Edition*, Cyrex Studios *Free UI Soundpack*, MuzStation *Free Music Starter Pack*
- **CC-BY** — *Mega Street Props Pack* by MeikWModels, *GrassMat* · *AsphaltMat*(차도 텍스처) by Stone Material
- **개발 도구** — [Claude Code](https://claude.com/claude-code) (Anthropic)

외부 에셋은 각 라이선스에 따라 이 저장소에 포함하지 않는다.
