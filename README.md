# FreeRunner

뉴욕풍 건물 옥상을 달리는 3인칭 파쿠르 타임어택 게임입니다.
Unreal Engine 5.9와 C++로 만들었고, 싱글플레이 전용입니다.

![도시 전경](Docs/Images/hero_city.jpg)

### 플레이 영상

[![FreeRunner 플레이 영상](https://img.youtube.com/vi/re8soOh7iwo/maxresdefault.jpg)](https://youtu.be/re8soOh7iwo)

이미지를 누르면 YouTube에서 영상을 볼 수 있습니다.

---

## 프로젝트 소개

Epic Games의 **Game Animation Sample(GASP)** 을 기반으로 약 4주 동안 혼자 개발한 프로젝트입니다.
GASP가 제공하는 모션 매칭 캐릭터 위에 벽 달리기, 벽 오르기, 슬라이딩 같은 파쿠르 동작을 C++로 추가했고, 게임 루프와 연출, 코스 맵 생성 도구까지 직접 만들었습니다.

개발은 AI 코딩 에이전트인 **Claude Code**와 함께 진행했습니다.
코드 초안은 AI가 빠르게 작성하게 하되, 구조와 기술 선택은 제가 결정했고, 결과가 맞는지는 자동 빌드 검증과 실제 플레이 테스트로 매번 확인했습니다.

| 항목 | 내용 |
|---|---|
| 기간 | 2026-11-26 ~ 2026-12-21 (약 4주) |
| 인원 | 1인 개발 (Claude Code 활용) |
| 엔진 | Unreal Engine 5.9 (GASP 5.8로 시작해 업그레이드) |
| C++ | 73개 파일, 약 14,600줄 |
| 에디터 자동화 | Python 약 6,000줄 (맵·UI·이펙트·사운드 생성, 플레이 테스트) |
| 작업 단위 | 커밋 약 180개, PR 70여 개 |

### 문서 구성

| 섹션 | 내용 |
|---|---|
| [게임 소개](#게임-소개) | 게임 규칙과 조작 |
| [기술 선택과 이유](#기술-선택과-이유) | 이동 방식, 샘플 확장 방식, 게임 루프 구조 등 주요 결정과 그 근거 |
| [주요 기능과 구현](#주요-기능과-구현) | 기능 7가지의 요약과 코드 위치 (상세는 접어 둠) |
| [아키텍처](#아키텍처) | 계층 구조, 서브시스템, 코드 둘러보기 |
| [AI와 함께 개발한 방식](#ai와-함께-개발한-방식) | 역할 분담, 작업 규칙, 실제 협업 사례 3가지 |
| [검증과 회귀 테스트](#검증과-회귀-테스트) | 빌드 검증, 플레이 테스트 자동화, 점검 스크립트 |
| [최적화 사례](#최적화-사례) | 측정값으로 정리한 최적화 9건 |
| [문제 해결 사례](#문제-해결-사례) | 증상·원인·해결·검증 순서로 정리한 5건 |
| [AI 협업을 돌아보며](#ai-협업을-돌아보며) | AI가 틀렸던 부분과 사람이 판단한 부분 |
| [한계와 다음 목표](#한계와-다음-목표) | 남은 과제 |
| [빌드와 실행](#빌드와-실행) · [크레딧](#크레딧) | 실행 방법, 사용한 외부 에셋 |

<details>
<summary><b>용어 정리</b> (문서에 자주 나오는 용어)</summary>

| 용어 | 뜻 |
|---|---|
| GASP | Game Animation Sample. Epic이 공개한 모션 매칭 캐릭터 샘플 프로젝트 |
| 모션 매칭 | 현재 이동 상태와 가장 잘 맞는 애니메이션 구간을 데이터베이스에서 매 프레임 찾아 재생하는 방식 (PoseSearch 플러그인) |
| Chooser | 조건 표에 따라 애니메이션이나 데이터베이스를 고르는 에셋 |
| Traversal | 샘플에 들어 있는 장애물 넘기 동작 (허들, 볼트, 맨틀 등) |
| Motion Warping | 애니메이션의 루트 이동을 목표 지점에 맞게 늘이거나 휘는 기능 |
| CMC / Mover | 캐릭터 이동 컴포넌트. CMC는 기존 `CharacterMovementComponent`, Mover는 새로 나온 이동 시스템 |
| PIE | Play In Editor. 에디터 안에서 게임을 실행하는 플레이 모드 |
| MCP | Model Context Protocol. AI가 외부 도구(여기서는 언리얼 에디터)를 호출하는 통로 |
| ISM | Instanced Static Mesh. 같은 메시를 한 번의 드로우로 여러 개 그리는 컴포넌트 |
| PCG | Procedural Content Generation. 규칙과 데이터로 오브젝트를 자동 배치하는 프레임워크 |
| slip | 발이 땅을 디딘 채 몸만 미끄러지는 정도. 디딤 발 속도 ÷ 몸 속도로 측정 |

</details>

---

## 게임 소개

출발 옥상에서 시작해 **할렘 → 상점 지구 → 고층 빌딩** 세 구역을 지나, 100m 높이 헬기장에 서 있는 빛 기둥에 닿으면 도착입니다.

- 거리로 떨어지면 슬로모션 연출 후 마지막으로 밟은 옥상에서 다시 시작하고, 기록에 10초가 더해집니다.
- 코스 곳곳의 보너스 구슬을 먹으면 3초가 줄어듭니다.
- 최종 점수는 **시간 점수**와 **파쿠르 점수**를 합한 값입니다. 처음에는 시간만 겨뤘는데, 그러면 장애물을 넘을 이유가 없어서 동작마다 점수를 주는 방식을 추가했습니다.

| 조작 | 키보드 | 패드 |
|---|---|---|
| 이동 / 시점 | WASD / 마우스 | 왼쪽·오른쪽 스틱 |
| 질주 | Left Shift | LB |
| 점프 · 파쿠르 | Space | A |
| 웅크리기 · 슬라이딩 | C | B |
| 재시작 | R | |
| 일시정지 | Esc, P | Start |

---

## 기술 선택과 이유

프로젝트 초반에 구조를 정할 때, AI가 엔진 소스와 샘플 에셋을 조사해 선택지와 장단점을 정리하고 제가 최종 결정을 내렸습니다. 각 결정이 실제로 어떤 대가를 치렀는지도 함께 적었습니다.

### 이동 시스템: Mover 대신 CMC 상속
- **배경**: GASP에는 Mover 캐릭터(기본값)와 CMC 캐릭터가 모두 들어 있음
- **선택 이유**
  - Mover는 UE 5.9에서도 Experimental 단계라 API 변경과 버그 위험이 있음
  - CMC는 레퍼런스가 많아 엔진 소스를 근거로 문제를 추적하기 쉬움
  - 샘플 CMC 캐릭터가 `ACharacter`를 바로 상속해서, C++ 클래스를 중간에 끼워 넣기 쉬움
- **대가**: 샘플의 CMC 쪽에는 슬라이딩이 없어서, Chooser를 복제하고 슬라이딩 데이터베이스 분기를 직접 추가함

### 샘플 확장 방식: 샘플 BP를 복제한 뒤 부모를 C++ 클래스로 교체
- `SandboxCharacter_CMC` → `BP_FRRunner`로 복제하고 부모를 `AFRRunnerCharacter`로 변경 (Reparent)
- 샘플의 애니메이션 연결(애님 BP, Chooser, PoseSearch)은 BP에 그대로 두고, 새 이동 로직과 게임 루프는 C++에 둠
- **이유**: 샘플 에셋은 용량 문제로 Git에서 추적하지 않아, 원본을 직접 고치면 되돌릴 수 없음. 복제본만 고치면 원본은 항상 기준점으로 남음

### 파쿠르 동작마다 상태 관리를 다르게
- **벽 달리기·벽 오르기**: CMC 커스텀 이동 모드(`PhysCustom`)
  - 바닥이 없는 상태라 Walking·Falling의 바닥 판정과 중력 처리를 그대로 쓸 수 없음
- **슬라이딩**: 이동 모드는 Walking으로 두고 플래그 + `CalcVelocity`/`GetMaxSpeed` 재정의
  - 바닥 위 동작이라 커스텀 모드로 만들면 경사·계단·바닥 판정을 다시 구현해야 함
  - 샘플 애님 BP도 Walking 상태를 기준으로 동작하므로 연결 비용이 적음

### 장애물 판정: 트레이스 기반 대신 샘플 Traversal 블록 재사용
- 옥상 오브젝트는 샘플의 `LevelBlock_Traversable`(가장자리 스플라인을 자동 생성하는 블록)을 상속해서 만듦
- **이유**: 샘플의 Traversal 로직(동작 선택, 몽타주, Motion Warping)을 그대로 쓸 수 있어, 4주 안에 동작 품질을 확보하는 데 유리
- **대가**: 이 블록 위에서만 동작함. 세로로 긴 블록에서는 판정이 안 돼서 건물은 본체 + 상단 200cm 캡으로 나눠서 조립함 ([한계](#한계와-다음-목표) 참고)

### 게임 루프: 액터 대신 월드 서브시스템
- 주행 상태, 시간, 점수, 리스폰은 `UFRRunSubsystem`이 관리
- **이유**
  - 맵에 매니저 액터를 배치하지 않아도 되고, 수명이 월드와 같음
  - 옥상 영역 같은 액터는 서브시스템에 등록해서 관리 → `GetAllActorsOfClass` 같은 전체 탐색이 필요 없음

### 데이터: 데이터 에셋 + 생성 스크립트
- 점수 규칙, 이펙트, 사운드, 연출 값은 `UPrimaryDataAsset`에 두고, 그 내용은 `Tools/`의 Python 표에서 생성
- **이유**: `.uasset`은 바이너리라 Git diff로 변경 내용을 볼 수 없음. 표를 고쳐 다시 생성하는 방식이면 어떤 값을 바꿨는지가 코드처럼 기록에 남음
- 맵·위젯·머티리얼도 같은 원칙으로 스크립트에서 생성

### 계층 간 통신: 델리게이트
- 게임플레이 코드는 UI 헤더를 include하지 않음. 이동·주행 이벤트는 델리게이트로 알리고 UI와 연출이 구독
- **이유**: 연출을 바꾸거나 빼도 이동·판정 코드를 건드리지 않아도 됨

---

## 주요 기능과 구현

기능마다 요약과 코드 위치를 먼저 적고, 구현 상세는 접어 두었습니다.

### 1. 파쿠르 이동

<table><tr>
<td><img src="Docs/Images/wallrun.jpg" alt="벽 달리기"></td>
<td><img src="Docs/Images/ledge_catch.jpg" alt="벽 오르기 후 가장자리 잡기"></td>
</tr><tr>
<td align="center">벽 달리기</td>
<td align="center">벽 오르기에서 가장자리 잡기로 이어지는 장면</td>
</tr></table>

샘플 이동 컴포넌트를 상속한 `UFRCharacterMovementComponent`에 벽 달리기, 벽 오르기, 벽 차고 점프, 슬라이딩, 공중 조향을 추가했습니다.
벽에 닿았을 때 카메라와 벽 사이 각도 하나로 세 가지 동작을 나누는 것이 핵심입니다.

**코드**: [벽 동작 진입 판정](Source/FreeRunner/Movement/FRCharacterMovementComponent.cpp#L428) · [같은 벽 판정](Source/FreeRunner/Movement/FRCharacterMovementComponent.cpp#L300) · [벽 오르기](Source/FreeRunner/Movement/FRCharacterMovementComponent.cpp#L157) · [벽 달리기](Source/FreeRunner/Movement/FRCharacterMovementComponent.cpp#L598) · [공중 조향](Source/FreeRunner/Movement/FRCharacterMovementComponent.cpp#L953)

<details>
<summary>구현 상세</summary>

**벽 동작 분기**
- 카메라 방향과 벽 정면 사이 각도로 동작 결정
  - 0~35도: 벽 타고 오르기
  - 35~110도: 카메라가 향한 쪽으로 벽 달리기
  - 그 이상(벽을 등진 상태): 동작 없음
- 공중에서는 벽에 닿으면 자동 진입, 땅에서는 점프 키로 진입

**같은 벽 재진입 방지**
- 건물 본체·지붕·난간이 서로 다른 액터라, 액터만 비교하면 오르기 실패 후 위아래 액터에 다시 붙는 문제 발생
- 법선 내적 0.98 이상 + 면 거리 30cm 이내를 같은 면으로 판정해 해결

**벽 오르기와 샘플 Traversal 연결**
- 매 프레임 손 높이에서 벽이 끝났는지 확인
- 윗면이 Traversal 블록이면 BP 이벤트로 샘플의 가장자리 잡기 몽타주에 넘김
- 샘플이 올라서지 못하는 지형(얇은 난간 뒤에 낮은 지붕 등)은 C++ 보조 올라서기로 처리

**그 밖의 동작**
- 벽 달리기: 1초 동안 진입 속도 유지, 벽 차고 점프로 맞은편 벽에 연결. 연속 벽 점프로 속도가 쌓이지 않도록 수평 속도 상한(840) 적용
- 슬라이딩: 복제한 Chooser에 이동 모드 열을 추가해 샘플 슬라이딩 데이터베이스 선택
- 조작감 보정: 늦은 점프 0.12초, 점프 입력 버퍼 0.15초, 공중 조향(출발 방향에서 30도까지)

**측정으로 정한 수치**
- 튜닝 값은 모두 `UPROPERTY(EditDefaultsOnly)`로 빼서 BP에서 조정
- 질주 점프 8.7m, 벽 달리기 질주 약 8m
- 벽 오르기 300~400cm 성공, 450cm부터 실패. 오르는 중 박차기를 쓰면 500cm까지 성공

</details>

### 2. GASP 샘플 확장

<table><tr>
<td><img src="Docs/Images/parapet_jump.jpg" alt="난간 박차기 점프"></td>
</tr><tr>
<td align="center">난간 박차기 점프</td>
</tr></table>

옥상 끝 난간에서는 샘플이 Vault 동작을 골라 건물 사이 틈으로 떨어뜨리는 문제가 있었습니다.
Vault 도중 점프 입력을 C++에서 가로채 난간 위에서 앞으로 뛰는 "난간 박차기"를 추가했고, 복제한 애님 BP에서 생기던 Chooser 타입 오류도 정리했습니다.

**코드**: [난간 박차기 발사](Source/FreeRunner/Movement/FRCharacterMovementComponent.cpp#L818) · [보조 올라서기](Source/FreeRunner/Movement/FRCharacterMovementComponent.cpp#L755)

<details>
<summary>구현 상세</summary>

**난간 박차기 점프**
- 샘플 BP는 몽타주 재생 중 점프 입력을 막으므로, `AFRRunnerCharacter`가 같은 입력 액션을 C++에 따로 바인딩
- Vault 진행률 0.42~0.60 구간의 입력만 받고 몽타주를 블렌드 없이 중단 (남은 루트 모션이 속도를 덮지 않도록)
- 샘플이 충돌·이동 모드를 되돌린 다음 틱에 발사. 같은 틱에 발사하면 Walking 전환이 위쪽 속도를 지움
- 측정: 질주로 7m 옆길을 일찍·중간·늦게 누른 경우 모두 건넘. 안 누르면 기존 Vault 그대로

**복제 Chooser 타입 오류**
- 복제한 애님 BP는 원본의 자식 클래스가 아니라서, 샘플 Chooser를 그대로 쓰면 플레이 내내 타입 오류 누적
- 중첩 Chooser가 다른 에셋을 가리키면 그 에셋의 컨텍스트가 따로 검사된다는 점을 확인
- 연결된 Chooser 4개를 모두 복제하고 컨텍스트를 다시 지정해 오류 0건

</details>

### 3. 점수와 콤보

동작 9종에 점수를 주고, 2초 안에 이어 하면 콤보 배율이 붙습니다.
같은 장애물에서 반복해 점수를 쌓을 수 없도록 한 판에 장애물과 동작 조합마다 한 번만 점수를 줍니다.

**코드**: [점수 처리](Source/FreeRunner/Gameplay/FRRunSubsystem.cpp#L85) · [샘플 Traversal 동작 분류와 장애물 탐색](Source/FreeRunner/Character/FRRunnerCharacter.cpp#L177)

<details>
<summary>구현 상세</summary>

- 규칙은 데이터 에셋 `UFRScoreSet`에 정의 (Python 스크립트로 생성)
- 점수 대상: 허들, 볼트, 맨틀, 가장자리 잡기, 박차기, 벽 달리기, 벽 차고 점프, 장애물 아래 슬라이딩, 난간 박차기
- 콤보: 2초 안에 다음 동작을 하면 배율 +0.1 (최대 2배)
- 중복 방지: `TSet`, 키는 장애물 액터 (액터가 없으면 위치 격자)
- 샘플 Traversal은 몽타주 이름으로 동작 종류를 구분
- 장애물 탐색
  - 벽 오르기에서 이어진 잡기: 오른 벽을 장애물로 사용
  - 그 외: 속도와 몸 방향 앞을 세 높이에서 구 스윕
  - 초기에는 속도 방향만 써서, 작은 옆 속도 때문에 엉뚱한 쪽을 훑는 버그가 있었음

</details>

### 4. 연출: 만화 컷, 히트스톱, 카메라

<table><tr>
<td><img src="Docs/Images/walljump_comic.jpg" alt="벽 차고 점프 순간의 만화 컷"></td>
</tr><tr>
<td align="center">벽 차고 점프 순간의 만화 컷</td>
</tr></table>

평소에는 실사 화면이지만, 큰 동작을 하는 순간에만 0.35초 동안 인쇄 만화 한 컷처럼 바뀌고 시간이 아주 잠깐 멈춥니다.
이동 코드는 연출을 전혀 모르고, 델리게이트 하나로 이벤트를 알리면 이펙트와 UI가 각자 반응하는 구조입니다.

**코드**: [이벤트 알림](Source/FreeRunner/Character/FRMovementFeedbackComponent.cpp#L284) · [이펙트·만화 컷 시작](Source/FreeRunner/Character/FRMovementFXComponent.cpp#L195) · [히트스톱](Source/FreeRunner/Character/FRMovementFXComponent.cpp#L318) · [카메라 거리 보정](Source/FreeRunner/Character/FRCameraModifier.cpp#L68)

<details>
<summary>구현 상세</summary>

**이벤트 구조**
- `UFRMovementFeedbackComponent`가 이동 이벤트를 받아 효과음을 내고, `OnMovementEvent` 델리게이트로 다시 알림
- 이펙트(`UFRMovementFXComponent`)와 HUD 효과 글자(BOING!, WHAM! 등)가 이 델리게이트를 구독

**만화 컷 후처리**
- 포스터화, 잉크 외곽선, 망점, 색판 어긋남을 후처리 머티리얼 하나로 처리
- 세기가 0보다 클 때만 블렌더블로 등록해 평소 비용 없음
- TSR(시간 누적 업스케일링) 환경에서 `SvPosition`으로 화면 비율을 계산하면 틀려서, `ViewportUV`와 씬 텍스처 버퍼 크기로 다시 계산

**히트스톱**
- 전체 시간 배율을 잠깐 0.05로 낮춤
- 낙하 슬로우처럼 다른 곳이 배율을 바꾸고 있으면 걸지 않고, 풀 때도 그 사이 값이 바뀌었으면 건드리지 않음
- 기록은 게임 시간 기준이라 히트스톱 동안 시계도 함께 멈춤

**연속 약화**
- 벽 점프를 연달아 하면 만화 컷이 계속 터져서 피로감이 컸음
- 1.6초 안 연속 동작은 세 번째마다만 원래 세기, 나머지는 0.45배

**카메라**
- 샘플 카메라 결과 위에 `UFRCameraModifier`가 시야각, 롤, 착지 흔들림, 거리 보정을 덧입힘
- 벽에 막히면 구 스윕으로 바로 당기고, 풀리면 천천히 복귀

</details>

### 5. 시작·엔딩 연출

<table><tr>
<td><img src="Docs/Images/ending_wide.jpg" alt="엔딩 원경"></td>
</tr><tr>
<td align="center">엔딩 원경</td>
</tr></table>

시작할 때는 타이틀 카메라가 출발 옥상으로 내려오고 캐릭터가 화면 안으로 걸어 들어온 뒤 조작이 시작됩니다.
옥상마다 지형이 달라서, 카메라가 가리지 않는 각도를 코드가 직접 찾아 고르도록 만들었습니다.
빛 기둥에 닿으면 캐릭터가 지나온 길을 돌아보고, 카메라가 반 바퀴 돌며 도시 전경으로 빠집니다.

**코드**: [시작 숏 선택](Source/FreeRunner/Gameplay/FRPresentationSubsystem.cpp#L351) · [걸어 들어올 위치 탐색](Source/FreeRunner/Gameplay/FRPresentationSubsystem.cpp#L478)

<details>
<summary>구현 상세</summary>

**시작 숏 자동 선택**
- 출발 지점 둘레로 카메라 후보 각도를 돌려 가며 트레이스로 평가
  - 카메라 자리가 비었는지
  - 캐릭터의 발·허리·머리가 가려지지 않는지
  - 걸어 들어올 길이 있는지, 화면 왼쪽에서 들어오는지
- 직접 보고 준 피드백(벽만 비춤, 1초만 보임, 반대로 걸어와 돌아섬 등)을 여러 차례 반영해 기준 조정

**타이밍**
- 출발 옥상까지 내려오는 카메라 비행은 직선이 기본, 건물에 막힐 때만 곡선으로 띄움
- 카메라가 멈추기 0.3초 전에 캐릭터가 화면에 들어오도록 걷기 시작 시각을 역산

**엔딩**
- 카메라가 캐릭터 정면에서 등 뒤 원경까지 반 바퀴 회전
- 원경으로 빠질 때 바라보는 점을 진행 70%부터 옮김. 처음부터 옮기면 카메라가 0.5초 만에 뒤집힘

</details>

### 6. 레벨 파이프라인

코스 맵은 에디터에서 손으로 배치하지 않고, 설계도와 Python 스크립트로 생성했습니다.
배치를 바꿀 때도 스크립트의 표를 고쳐서 다시 만들기 때문에, 지붕 높이 하나를 바꿔 보고 주변이 어떻게 달라지는지 몇 초 만에 확인할 수 있었습니다.

| 설계도 | 생성 스크립트 | 결과 |
|---|---|---|
| [`Docs/Design/course_plan.html`](Docs/Design/course_plan.html) | [`Tools/LevelKit/build_course01.py`](Tools/LevelKit/build_course01.py) | 건물 260여 채, 옥상 오브젝트 2,600여 개 |

**코드**: [건물 키트](Source/FreeRunner/World/FRBuilding.h) · [옥상 오브젝트 키트](Source/FreeRunner/World/FRRooftopProp.h) · [엘리베이터](Source/FreeRunner/World/FRElevator.h) · [안전한 리스폰 위치 탐색](Source/FreeRunner/Gameplay/FRRooftopZone.cpp#L145)

<details>
<summary>구현 상세</summary>

**C++ 키트**
- `AFRBuilding`: 크기, 지붕 높이, 면별 난간만 정하면 본체·Traversal 캡·난간·옥상 영역을 조립
- `AFRRooftopProp`: 실외기, 물탱크, 덕트, 비계 등 20여 종. 판정용 조각과 겉모습 메시를 분리
- `AFRElevator`: 발판 버튼으로 움직이는 공사용 엘리베이터. 움직이는 동안에만 Tick

**생성 전 검사**
- `check_harlem()` 등에서 경사로 없는 1.5m 초과 단차, 크로싱 양 끝 높이 불일치, 34도 넘는 경사로를 미리 검출

**배경과 거리**
- City Sample 건물 126채와 가로수·가로등·횡단보도를 PCG와 데이터 테이블로 배치
- 배경 건물 옥상에 착지하면 페널티 없이 직전 옥상으로 복귀

**재질**
- 월드 정렬 외벽, HLSL로 그린 창문(가짜 방 내부, 불 켜진 창, 빗물 자국)까지 스크립트로 생성

</details>

### 7. UI와 사운드

위젯과 사운드 설정도 스크립트로 생성하고, 게임플레이 코드와는 델리게이트로만 연결했습니다.

**코드**: [HUD](Source/FreeRunner/UI/FRHUD.h) · [주행 HUD 위젯](Source/FreeRunner/UI/FRRunHUDWidget.h) · [음악 서브시스템](Source/FreeRunner/Core/FRMusicSubsystem.h)

<details>
<summary>구현 상세</summary>

- 위젯의 생김새와 애니메이션은 `Tools/UI/build_run_ui.py`가 통째로 생성 (WBP를 손으로 고치지 않음)
- 효과음, 음악, 이펙트, 연출, 점수 설정은 모두 데이터 에셋 + 생성 스크립트
- 음악은 효과음이 날 때 잠깐 줄어들고(덕킹), 일시정지·낙하 중에는 저역 통과 필터로 먹먹하게 처리

</details>

---

## 아키텍처

```mermaid
flowchart TD
    UI["UI<br/>AFRHUD · 위젯"]
    subgraph Game["게임 계층"]
        CH["Character<br/>러너 · 피드백 · 이펙트 · 카메라"]
        MV["Movement<br/>UFRCharacterMovementComponent"]
        GP["Gameplay<br/>주행 · 기록 · 연출 서브시스템"]
        WD["World<br/>건물 · 오브젝트 · 엘리베이터 키트"]
    end
    CORE["Core<br/>데이터 에셋 타입 · 로그 · 음악 서브시스템"]
    UI --> Game
    Game --> CORE
    GP -. "델리게이트 (OnScoreAdded, OnPhaseChanged 등)" .-> UI
    CH -. "OnMovementEvent" .-> UI
```

- **의존 방향**: UI → 게임 계층 → Core 한 방향으로만 의존. 하위 계층은 상위 계층에 델리게이트로만 알림
- **서브시스템**
  - `UFRRunSubsystem`: 주행 상태, 시간, 점수, 리스폰
  - `UFRRecordSubsystem`: SaveGame 기반 기록
  - `UFRPresentationSubsystem`: 시작·엔딩 숏
  - `UFRMusicSubsystem`: 곡 교차 전환, 덕킹
- **성능 규칙**
  - 새 액터·컴포넌트는 Tick 꺼짐이 기본, 필요한 동안만 켬 (엘리베이터는 움직일 때만, 연출 카메라는 숏 재생 중에만)
  - 매 프레임 실행 경로에서는 힙 할당 금지
  - 액터 목록은 `GetAllActorsOfClass` 대신 서브시스템에 등록해서 관리

### 코드 둘러보기

코드를 처음 보신다면 아래 순서를 추천합니다.

| 순서 | 파일 | 볼 부분 |
|---|---|---|
| 1 | [FRCharacterMovementComponent.cpp](Source/FreeRunner/Movement/FRCharacterMovementComponent.cpp) | 벽 동작 진입 판정과 커스텀 이동 모드 (`TryStartWallAction`, `PhysWallRun`, `PhysWallRunUp`) |
| 2 | [FRRunnerCharacter.cpp](Source/FreeRunner/Character/FRRunnerCharacter.cpp) | 샘플 BP와의 연결, 입력 바인딩, 낙하 랙돌 처리 |
| 3 | [FRRunSubsystem.cpp](Source/FreeRunner/Gameplay/FRRunSubsystem.cpp) | 주행 상태 흐름, 낙하·리스폰, 점수 |
| 4 | [FRMovementFXComponent.cpp](Source/FreeRunner/Character/FRMovementFXComponent.cpp) | 이벤트 구독, 만화 컷, 히트스톱 |
| 5 | [FRPresentationSubsystem.cpp](Source/FreeRunner/Gameplay/FRPresentationSubsystem.cpp) | 시작 숏 자동 선택 |
| 6 | [build_course01.py](Tools/LevelKit/build_course01.py) | 표 기반 코스 생성 |

---

## AI와 함께 개발한 방식

이 프로젝트는 Claude Code와 함께 만들었습니다.
처음부터 정해 둔 원칙은 "초안은 AI가 빠르게 쓰되, 무엇을 어떤 구조로 만들지는 제가 정하고, 맞는지는 숫자로 확인한다"였습니다.

### 역할 분담

| 제가 맡은 일 | AI가 맡은 일 |
|---|---|
| 기획과 게임 감각 판단 (조작감, 연출 톤, 난이도) | 엔진 소스와 샘플 에셋 구조 조사 |
| 구조와 기술 선택 결정, 설계 리뷰 | 선택지와 장단점 정리, 승인된 설계의 코드 초안 작성 |
| 플레이 결과를 보고 원인 판단, 검증 범위 지시 | 수정 후 플레이 테스트로 재측정 |
| 병합과 배포 결정 | 빌드 검증, 포맷, 커밋, PR 작성 |

### 규칙을 문서로 남기기 ([`CLAUDE.md`](CLAUDE.md))

AI는 대화가 새로 시작되면 이전 맥락을 잊습니다. 그래서 지켜야 할 규칙과 그동안의 결정을 저장소의 `CLAUDE.md`에 적어 두고, 매번 같은 기준에서 작업이 시작되도록 했습니다.

- **설계 승인**: 구조가 바뀌는 작업은 코드를 쓰기 전에 클래스·데이터 배치, 공개 인터페이스, 성능과 예외 상황 대응을 먼저 요약해서 승인을 받습니다.
- **코딩 표준**: `FR` 접두사, `TObjectPtr`/`TWeakObjectPtr`, `IsValid()` 검사, 매직 넘버 금지를 정했고, 확실하지 않은 엔진 API는 추측하지 않고 엔진 소스에서 시그니처를 확인하도록 했습니다.
- **예외 상황 목록**: 동작 도중 낙하나 리스폰이 일어나면 이동 모드, 충돌, 카메라, 타이머를 모두 원래대로 되돌리는지 확인합니다.
- **결정 기록**: 왜 그렇게 했는지와 측정값을 날짜와 함께 남겨, 다음 대화에서 같은 실수를 반복하지 않도록 했습니다.

### 에디터 조작 (Unreal MCP)

UE 5.9에 내장된 MCP 플러그인을 통해 AI가 에디터에 접속해 Python을 실행할 수 있게 했습니다. 에디터를 조작하기 전에는 목적, 대상, 변경 목록, 되돌릴 수 있는지를 먼저 보여 주고 승인을 받도록 했습니다.

- BP 변수와 그래프, Chooser 행, 몽타주 노티파이 같은 에셋 구조를 추측하지 않고 직접 읽어서 확인했습니다.
- 맵, UI, 이펙트, 사운드 에셋을 스크립트로 생성했습니다.
- PIE를 띄워 실제 입력으로 플레이하고, 결과를 숫자로 읽어 왔습니다. 자세한 내용은 [검증과 회귀 테스트](#검증과-회귀-테스트)에 정리했습니다.

### 실제 협업 사례

**사례 1. 설계 승인과 검증 범위 지시: 점수 기능**

점수 기능은 바로 구현하지 않고, AI가 먼저 규칙에서 갈리는 지점 네 가지를 선택지로 정리했습니다. 저는 "장애물마다 한 번만 점수", "콤보 배율 도입", "기준 시간보다 빠른 만큼 시간 점수", "최종 점수 순 순위"를 골랐고, 그 뒤에 구현이 시작됐습니다.

<details>
<summary>진행 과정</summary>

- 첫 구현 보고에는 "허들·볼트·벽 차고 점프·슬라이딩·난간 박차기 점수는 플레이로 확인하지 못함"이 적혀 있었음
- 제가 "추가한 기능을 점검했는지, 기존 시스템에 영향이 없는지도 확인했는지" 되물어 검증 범위를 넓힘
- 아홉 동작을 모두 실제 입력으로 다시 테스트했고, 버그 3개를 찾음
  - 슬라이딩 효과 글자에 점수가 붙지 않음: 시각으로 맞추고 있었는데 슬라이딩 점수는 글자보다 늦게 옴 → 동작 종류로 맞추도록 수정
  - 벽 오르기에서 이어진 맨틀에서 장애물을 찾지 못함: 벽에 붙어 있어 앞 스윕이 벽을 못 잡음 → 오른 벽을 장애물로 사용
  - 동작 개수 표시가 단수일 때도 복수형
- 재시작, 같은 장애물 재시도, 콤보 끊김, 기존 이펙트와 히트스톱까지 회귀 점검 후 병합

</details>

**사례 2. 설계 초안의 수치를 측정으로 수정: 벽 달리기**

AI가 낸 벽 달리기 설계 초안의 수치는 이론상으로는 맞아 보였지만, 플레이 테스트에서 세 군데가 맞지 않았습니다. 초안을 그대로 받지 않고 측정 결과에 따라 고쳤습니다.

<details>
<summary>바꾼 값과 이유</summary>

| 값 | 초안 → 최종 | 이유 |
|---|---|---|
| 벽 달리기 진입 최대 각도 | 60 → 40도 | 벽 오르기 정면 판정(44도)과 겹침 |
| 벽 차고 점프 옆 속도 | 500 → 400 | 맞은편 벽에 닿을 때 진입 각도가 40도를 넘어 붙지 않음 |
| 벽 중력 | 600 → 500 | 5.5m 갭을 건넌 뒤 착지 높이가 모자람 |

이후 카메라 각도로 세 동작을 나누는 지금의 방식으로 판정을 다시 정리했습니다.

</details>

**사례 3. 재현되지 않는 버그를 끝까지 추적: 저프레임 벽 오르기 실패**

코스 주행 테스트에서 3m 벽을 오르다 가장자리를 잡고 떨어지는 문제가 나왔는데, 에디터를 다시 켜자 재현되지 않았습니다. 그냥 넘기지 않고 "오래 켜 둔 에디터는 프레임이 낮았다"는 점에서 가설을 세웠습니다.

<details>
<summary>진행 과정</summary>

- `t.MaxFPS 20~60`으로 프레임을 제한해 재현 → 30fps 이하에서 샘플 잡기 몽타주가 초반에 캐릭터를 80cm 더 끌어내림
- 샘플 몽타주는 고칠 수 없으므로, 잡기가 가장자리 아래에서 끝나면 C++에서 다시 올리는 보완책을 추가
- 재시작한 에디터에서는 원래 실패가 나오지 않아서, 잡기 도중 캐릭터를 강제로 80cm 내리는 방식으로 실패를 만들어 6/6 회복 확인
- 이후 오르기 테스트를 15~60fps에서 모두 통과

</details>

### Git 작업 방식

- 브랜치는 `feature/*` → `dev` → `main` 순서로, 모든 변경은 PR로 병합했습니다.
- PR 본문에는 "확인한 것"과 "확인 못 한 것"을 나눠 적었습니다. 에셋 변경은 PR 화면에서 보이지 않기 때문에 플레이 테스트 결과를 함께 남겼습니다.
- 개발 당시에는 무료 요금제의 비공개 저장소라 GitHub 브랜치 보호를 쓸 수 없어서, 로컬 `pre-push` 훅을 만들어 `main`과 `dev`에 대한 직접 푸시를 막았습니다.
- 5GB가 넘는 샘플 에셋이 Git 밖에 있기 때문에 `git add -A`는 금지하고, 파일 경로를 지정해서만 스테이징했습니다.

---

## 검증과 회귀 테스트

AI가 작성한 코드는 그럴듯해 보여도 틀린 경우가 있습니다. 그래서 완료라고 보고하기 전에 반드시 거치는 검증 단계를 만들었습니다.

| 단계 | 방법 | 확인하는 것 |
|---|---|---|
| 1. 빌드·포맷 | `ValidateBuild.bat`, `FormatCode.bat --check` | 컴파일 에러, 코드 스타일 |
| 2. 플레이 테스트 자동화 | PIE + 입력 주입 | 동작 성공 여부, 수치, 기존 기능 회귀 |
| 3. 전용 점검 스크립트 | UI·이펙트·리스폰·맵 규칙 검사 | 눈으로 놓치기 쉬운 데이터 오류 |
| 4. 애니메이션 점검 | 발 미끄러짐(slip) 측정 | 속도와 모션 보폭 불일치 |

<details>
<summary>1단계: 빌드와 포맷</summary>

- `ValidateBuild.bat`
  - C++ 수정 후 에디터 타깃을 빌드하고 결과 코드 반환 (성공 / 컴파일 에러 / 환경 문제 / Live Coding 켜짐)
  - 에러가 나면 첫 번째 에러부터 고치고 다시 빌드, 최대 5회까지 반복. 그래도 안 되면 멈추고 보고
  - 빌드를 통과시키려고 기능 코드를 지우거나 경고를 끄는 것은 금지
- `Tools/Lint/FormatCode.bat --check`: clang-format(Epic 스타일) 일치 여부 확인

</details>

<details>
<summary>2단계: 플레이 테스트 자동화</summary>

PIE를 띄우고 Enhanced Input에 실제 입력을 넣어 플레이한 뒤, 이동 모드·몽타주 이름·위치·HUD 글자를 매 프레임 읽어서 판정했습니다.

- 연속 입력은 Slate pre-tick 콜백에서 매 틱 주입 (한 번만 넣으면 캐릭터가 거의 움직이지 않음)
- 동작 테스트 예시
  - 마주 보는 벽 사이: 벽 달리기 0.5초마다 벽 차고 점프 3번 → 반대편 착지
  - 500cm 벽: 박차기 없이 실패, 박차기를 쓰면 성공
- 코스 주행 테스트
  - 할렘 크로싱 20/20, 상점 지구 11/11, 고층 구역 19단계 통과
  - 이 과정에서 저프레임 환경에서만 가장자리 잡기가 실패하는 버그 발견 (협업 사례 3)
- 점수 기능 회귀 점검
  - 9개 동작 모두 실제 입력으로 점수 확인
  - 재시작 시 0점, 같은 장애물 재시도, 콤보 끊김, 보너스 반영 확인
  - 기존 이펙트·효과 글자·히트스톱·UI 소리에 영향 없는지 확인

</details>

<details>
<summary>3단계: 전용 점검 스크립트</summary>

| 스크립트 | 검사 내용 |
|---|---|
| `Tools/UI/check_run_ui.py` | 위젯별 표시 상태·글자·투명도, 메뉴 버튼을 실제 경로로 눌러 화면 전환 확인 |
| `Tools/FX/check_fx.py` | Niagara 시스템별 입자 데이터를 덤프해, 모든 입자가 원점·기본 크기에 머무는 고장 난 이미터 검출 |
| `Tools/LevelKit/check_respawn.py` | 옥상 꾸밈에 가려진 리스폰 지점 검출(264곳 중 98곳), PIE에서 떨어뜨려 안전한 자리에 부활하는지 확인 |
| `check_harlem()` 등 | 맵 생성 전 단차·경사로·크로싱 높이 규칙 위반 검출 |
| `Tools/LevelKit/ensure_ism_usage.py` | ISM 재질 사용 플래그 누락 검출 (재시작 직후나 패키징에서만 회색으로 보이던 문제) |

</details>

<details>
<summary>4단계: 발 미끄러짐 측정</summary>

- 새 동작을 넣거나 이동 속도를 바꾸면 디딤 발 속도와 몸 속도의 비율(slip) 측정
- 벽 달리기는 처음 쓴 Mixamo 모션이 2.6~3배속으로 재생돼 발이 헛돎
- 샘플 질주 모션을 기울이고 좌우 반전한 전용 모션으로 교체 → slip 중앙값 0.17~0.37, 재생 속도 0.83~1.16

</details>

보고할 때는 "고쳤다"가 아니라 "전에는 X였고 지금은 Y"로 적도록 했고, 측정하지 못한 항목은 "확인 못 한 것"에 따로 남겼습니다.

---

## 최적화 사례

모든 수치는 에디터 플레이 모드에서 같은 장면을 켬/끔으로 비교한 값입니다.
프레임 중앙값 약 9.3ms 가운데 이 프로젝트의 게임 스레드 코드가 차지하는 비중은 1ms 이하였습니다.

| 문제 | 해결 | 결과 |
|---|---|---|
| START 버튼을 누를 때 끊김 | 타이틀 화면 동안 캐릭터를 숨긴 채 미리 생성 | 48~59ms → 12~15ms |
| 플레이 시작 직후 약 10번 끊김 | 가상 텍스처 풀 크기 고정 | 재생성 0회 |
| 공원 쪽 프레임 저하 | 40m 밖 나무 흔들림(WPO) 비활성화 | +3.7ms → +1.7ms |
| 액터 수 과다 | 판정 없는 조각을 ISM 인스턴스로 통합 | 액터 7,402 → 5,295 |

<details>
<summary>전체 9건 보기 (원인 포함)</summary>

| 문제 | 원인 | 해결 | 결과 |
|---|---|---|---|
| START 버튼을 누를 때 끊김 | 캐릭터 생성(BP 구성, 애님, 외형 액터)이 한 프레임에 몰림 | 타이틀 화면 동안 캐릭터를 숨긴 채 미리 생성, START 때는 빙의만 ([코드](Source/FreeRunner/Gameplay/FRGameMode.cpp#L35)) | 프레임 48~59ms → 12~15ms |
| 플레이 시작 직후 약 10번 끊김 | 가상 텍스처 풀이 모자라 에디터가 풀을 키울 때마다 전체 재생성 | 포맷별 풀 크기를 측정해 `DefaultEngine.ini`에 고정 | 재생성 0회 |
| 공원 쪽 프레임 저하 | 바람에 흔들리는 Nanite 나무의 정점 이동(WPO)을 먼 거리까지 계산 | 40m 밖에서 WPO 비활성화 | +3.7ms → +1.7ms |
| 액터 수 과다 | 옥상 오브젝트의 받침·다리 조각이 모두 개별 액터 | 판정이 필요 없는 조각은 ISM 충돌 인스턴스로 통합 | 액터 7,402 → 5,295, 맵 64 → 59MB |
| 외벽 장식 비용 | 코니스·띠·창턱 약 24,000개 | 충돌 없는 ISM 3개로 묶음 ([코드](Source/FreeRunner/World/FRBuilding.cpp#L260)) | 켬/끔 프레임 차이 없음 |
| 이펙트 동시 재생 | 버스트 이펙트 11종 | 엔진 풀 사용, 지속 이펙트는 컴포넌트 재사용 | 0.25초마다 11종을 띄워도 중앙값 16.6ms (없을 때 15.5~17.6ms) |
| 만화 컷 후처리 | 상시 적용하면 매 프레임 비용 | 효과가 있을 때만 블렌더블 등록 | 켬 8.7ms / 끔 9.3ms |
| 패키지에서 데이터 누락 | 소프트 경로로만 읽는 데이터 에셋을 쿠커가 찾지 못함 | 데이터 폴더를 항상 쿠킹하도록 지정 | 패키지에 데이터·이펙트·사운드 포함 확인 |
| 프로젝트 용량 | 사용하지 않는 샘플·외부 팩 | 실제 의존 관계를 추적해 그 밖의 에셋만 삭제 | 8.4GB 정리, 누락 참조 0건 |

</details>

---

## 문제 해결 사례

| 문제 | 핵심 원인 |
|---|---|
| Traversal 중 캐릭터가 옆으로 2.5~4.2m 끌려감 | 샘플 함수가 스케일된 블록에서 단위를 섞어 계산 |
| 오래 켜 둔 에디터에서만 벽 오르기 실패 | 30fps 이하에서 샘플 몽타주가 캐릭터를 80cm 더 끌어내림 |
| 리스폰 직후 누운 자세가 남음 | 애님 그래프가 랙돌 중 기운 상태를 월드 기준으로 기억 |
| Niagara 모듈이 오류 없이 동작하지 않음 | 특정 입자 속성 사용 시 모듈 전체가 무시됨 |
| 패키지 빌드에서만 데이터가 빠짐 | 소프트 경로 참조를 쿠커가 탐색하지 못함 |

<details>
<summary>Traversal 중 캐릭터가 옆으로 2.5~4.2m 끌려감</summary>

- **증상**: 크기를 늘린 블록에서 허들·맨틀·벽 오르기 끝 동작 때 캐릭터가 옆으로 미끄러짐
- **원인**: 샘플 `GetLedgeTransforms`가 스케일된 블록에서 스플라인 거리와 길이의 단위를 다르게 계산. 짚는 지점이 가장자리의 30~70% 범위로 몰렸고 Motion Warping이 그쪽으로 끌어당김
- **해결**: 샘플 블록의 자식 BP에서 함수를 재정의해 월드 좌표(cm)로 계산. 자식 클래스라 샘플의 형 변환·클래스 검사도 그대로 통과
- **검증**: 허들·맨틀·난간 벽 오르기 모두 옆 이동 0

</details>

<details>
<summary>오래 켜 둔 에디터에서만 3m 벽 오르기 실패</summary>

- **증상**: 주행 테스트 중 가장자리를 잡았다가 떨어짐. 에디터를 다시 켜면 재현되지 않음
- **원인**: `t.MaxFPS`로 프레임을 제한해 보니 30fps 이하에서 샘플 잡기 몽타주가 초반에 캐릭터를 80cm 더 끌어내려, 가장자리 아래에서 동작이 끝남
- **해결**: 가장자리를 잡은 시각을 기억해 두고, 샘플 동작이 끝났을 때 발이 가장자리보다 5~150cm 아래면서 벽에 붙어 있으면 보조 올라서기로 다시 올림 ([코드](Source/FreeRunner/Movement/FRCharacterMovementComponent.cpp#L791))
- **검증**: 잡기 도중 캐릭터를 강제로 80cm 내려 실패 상황을 만들고 6/6 회복 확인

</details>

<details>
<summary>리스폰 직후 누운 자세가 남음</summary>

- **원인**: 랙돌 중 메시 컴포넌트가 몸을 따라 기울었고, 애님 그래프가 그 기운 상태를 월드 기준으로 기억함
- **해결**: 옥상으로 옮긴 뒤에 랙돌 해제(거리에서 충돌을 켜면 낙하 판정과 다시 겹침), `InitAnim(true)` + `ResetAnimInstanceDynamics`로 애님 인스턴스 재시작

</details>

<details>
<summary>Niagara 모듈이 아무 오류 없이 동작하지 않음</summary>

- **원인**: Set Parameters 식에 `Particles.UniqueID`를 쓰면 모듈 전체가 무시됨. 새로 넣은 식이 컴파일 결과에 빠지는 경우도 있었음 (편집기는 최신 상태로 표시)
- **해결**: 난수는 `Particles.MaterialRandom` 기반으로 변경, 식 갱신을 빌드 중과 컴파일 후 두 번 실행. 그래도 남는 문제는 `check_fx.py`로 찾아 복구

</details>

<details>
<summary>패키지 빌드에서만 점수·이펙트·사운드가 빠짐</summary>

- **원인**: 데이터 에셋을 C++ 기본값의 소프트 경로로만 읽어, 쿠커의 참조 탐색에 걸리지 않음
- **해결**: 데이터 폴더를 항상 쿠킹하도록 설정
- **검증**: 패키지 파일 목록에서 에셋 포함 확인, 실행 확인

</details>

---

## AI 협업을 돌아보며

### AI가 틀렸던 부분과 막은 방법

- Python `unreal.Rotator`의 인자 순서를 잘못 가정해서, 목재 더미가 눕지 않고 세워져 있던 적이 있습니다. 이후 엔진 시그니처를 확인하고 키워드 인자로 쓰도록 규칙에 추가했습니다.
- `gh pr merge --delete-branch`가 에디터가 켜진 상태에서 로컬 브랜치를 옛 버전으로 바꾸는 바람에 맵이 되돌아간 일이 있었습니다. 병합 절차를 문서로 고정하고 이 옵션은 쓰지 않기로 했습니다.
- 기존 BP 그래프에 노드를 추가하는 도구를 썼더니 다른 코멘트 박스가 사라졌습니다. 이후 기존 그래프는 노드 단위 도구로만 수정하도록 기록했습니다.
- 오프스크린 캡처에는 노출 적응이 없어서, 조명이 너무 어둡다고 잘못 판단할 뻔했습니다. 그 뒤로 조명 판단은 실제 게임 화면 캡처로만 했습니다.

### 사람이 판단해야 했던 부분

조작감은 숫자만으로 정해지지 않았습니다. 공중 조향은 "더 자유롭게"와 "좌우로 너무 멀리 간다"는 피드백 사이를 오가며 하루에 세 번 바뀌었고, 마지막 기준은 결국 직접 해 본 느낌이었습니다.
실사 화면에 순간적으로 만화 컷을 섞는 연출 톤, "너무 넓고 단순하다"는 판단에서 시작한 코스 밀도 조정, 점수제 도입 같은 방향도 제가 정했고, AI는 선택지와 장단점을 정리하는 역할을 했습니다.

### 정리하며

AI 덕분에 조사와 구현, 반복 측정의 속도는 크게 빨라졌습니다. 다만 그 속도가 의미를 가지려면 설계 승인, 자동 빌드 검증, 플레이 테스트처럼 잘못된 결과를 빨리 걸러 내는 장치가 먼저 있어야 한다는 것을 배웠습니다.

---

## 한계와 다음 목표

### 한계
- **장애물 판정이 샘플 블록에 묶여 있음**: 샘플 Traversal은 `LevelBlock_Traversable` 블록에서만 동작해서, 임의의 메시 위에서는 허들·맨틀을 쓸 수 없습니다. 코스는 이 제약에 맞춰 블록으로 조립했습니다.
- **측정하지 못한 항목**: 콤보 최대 2배는 2초 안에 동작을 열 번 이어 가기 어려워 플레이 테스트로 확인하지 못했습니다. 엔딩 카메라 궤도에는 충돌 처리가 없어서, 위치에 따라 옆 건물에 가까이 지나갈 수 있습니다.
- **조작감 기준이 한 사람의 체감**: 수치는 측정으로 정했지만, 그 목표값은 제 플레이 감각 기준입니다. 다른 사람의 플레이 테스트는 아직 하지 못했습니다.
- **성능 수치는 에디터 기준**: 최적화 수치는 에디터 플레이 모드에서 잰 값이고, 패키지 빌드에서는 따로 측정하지 않았습니다.

### 다음 목표
- 트레이스 기반 장애물 판정으로 일반 메시에서도 Traversal 지원
- 매달리기 같은 새 파쿠르 동작, 걸으면서 팔을 푸는 상체 애니메이션(상체 슬롯 추가 필요)
- 패키지 빌드 기준 성능 측정과 프리미티브 약 2만 3천 개의 겹침 이벤트 정리
- 외부 플레이 테스트로 점수 밸런스와 조작감 수치 재조정

---

## 빌드와 실행

<details>
<summary>준비물과 외부 에셋 설치</summary>

### 준비물
- Unreal Engine 5.9
- Visual Studio (C++ 게임 개발 워크로드, 필요한 구성 요소는 `.vsconfig` 참고)
- Git LFS

### 외부 에셋 설치
이 저장소에는 소스 코드와 직접 만든 에셋(`Content/FreeRunner/`, LFS)만 들어 있습니다. 샘플과 외부 팩은 용량 때문에 포함하지 않았으므로, 에디터의 Fab 탭에서 같은 프로젝트에 설치해야 합니다.

| 에셋 | 용도 |
|---|---|
| Game Animation Sample (5.8 이상) | 캐릭터·애니메이션 기반 |
| City Sample Buildings | 배경 건물, 외벽 텍스처 |
| Stylized Character Kit: Casual 01 | 캐릭터 외형 |
| Old Air Conditioner, Construction Site Vol.1, City Street Props | 옥상 오브젝트 메시 |
| DZ Sample Trees, Mega Street Props Pack, GrassMat | 거리·공원 꾸밈 |
| Whoosh Sound Effects Pack Lite, Free UI Soundpack, Free Music Starter Pack | 효과음, UI 소리, 음악 |

</details>

```powershell
git clone https://github.com/II7-Git/FreeRunner.git
git config core.hooksPath Tools/Git/hooks   # main/dev 직접 푸시 방지 훅
.\ValidateBuild.bat                          # FreeRunnerEditor Win64 Development 빌드
```

- 팩 설치 후 에디터에서 `Tools/LevelKit/ensure_ism_usage.py`를 한 번 실행해 주세요. (외부 재질의 ISM 사용 플래그 설정)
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

- **Epic Games**: Unreal Engine, Game Animation Sample, City Sample Buildings
- **글꼴**: [Bangers](https://fonts.google.com/specimen/Bangers) (SIL Open Font License)
- **Fab 에셋**: Stylized Character Kit: Casual 01, Construction Site Vol.1, City Street Props, Old Air Conditioner, DZ Sample Trees, Hove Audio *Whoosh Sound Effects Pack Lite Edition*, Cyrex Studios *Free UI Soundpack*, MuzStation *Free Music Starter Pack*
- **CC-BY**: *Mega Street Props Pack* (MeikWModels), *GrassMat*·*AsphaltMat* (Stone Material)
- **개발 도구**: [Claude Code](https://claude.com/claude-code) (Anthropic)

외부 에셋은 각 라이선스에 따라 이 저장소에 포함하지 않았습니다.
