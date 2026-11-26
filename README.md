# FreeRunner

현대식 건물 옥상을 달리는 3인칭 파쿠르 러닝 게임 (Unreal Engine 5.9, 싱글플레이)

- 기반: Epic Games의 Game Animation Sample (모션 매칭, Traversal)
- 게임 모듈: `FreeRunner` (C++) + 블루프린트

## 저장소 구성
- 추적: `Source/`, `Config/`, `FreeRunner.uproject`, `Tools/`, `Docs/`, `Content/FreeRunner/`(Git LFS)
- 미추적: Game Animation Sample 원본 에셋(`Content/` 중 `FreeRunner/` 외). 새로 받을 때는 Fab에서 Game Animation Sample 프로젝트를 만든 뒤 그 `Content/`를 이 저장소에 덮어쓴다.

## 빌드
```
ValidateBuild.bat
```
`FreeRunnerEditor Win64 Development`를 빌드한다. 엔진은 `UE_ROOT` 환경 변수, 레지스트리, 기본 설치 경로 순으로 찾는다.
