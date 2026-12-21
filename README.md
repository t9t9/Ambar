# ÁMBAR · 빛의 도시

**[▶ 브라우저에서 바로 플레이](https://t9t9.github.io/Ambar/?lang=ko)**　·　**한국어** · [English](README.en.md)

<a href="https://t9t9.github.io/Ambar/?lang=ko"><img src="gif/web.gif" width="800" height="450" alt="케이블카에서 뛰어내려 언덕에 착지하기"></a>

빛의 도시에서 나만의 길을 찾는 여행은 금빛 다리에서 시작됩니다. 케이블카가 마지막 아치를 지날 때, 발아래 안개 속을 들여다보세요. 검은 옷을 입은 뱃사공이 노를 내려놓고 풍등을 띄웁니다. 객차에서 뛰어내려 바람을 타면 그 작은 불빛을 따라갈 수 있어요.

**웹 버전**에서는 Windows판의 C++ 도시 생성기와 Rust 이동·충돌 물리를 WebAssembly로 빌드했습니다. WebGL 2가 나선길과 창문, 펄럭이는 천을 그리고 Web Audio로 배경 음악과 효과음을 재생합니다. 여섯 정류장을 도는 케이블카를 타거나 **T**로 도시 상공을, **B**로 수면 위를 둘러보세요.

WebGL 2와 그래픽 가속이 필요합니다. 터치 화면에서는 왼쪽 스틱을 밀어 이동하고 오른쪽을 드래그해 시점을 바꾸세요. 두 손가락으로 확대·축소할 수 있습니다.

[소스 코드와 빌드 방법](source/README.md)

**Windows x64** · [한국어](https://github.com/t9t9/Ambar/releases/latest/download/Ambar.exe) · [English](https://github.com/t9t9/Ambar/releases/latest/download/Ambar-EN.exe) · [Releases](https://github.com/t9t9/Ambar/releases/latest)

### City of Light · [Play in English](https://t9t9.github.io/Ambar/?lang=en)

The streets spiral above a sea of mist. Ride a cable car from the Golden Bridge and unfold your glider to follow the lanterns. The web edition brings the original C++ city and Rust physics to WebAssembly, with WebGL 2 rendering and Web Audio. [English story, development notes and controls](README.en.md)

## 첫 여행

1. 웹에서 **여행 시작**을 선택하세요. **H**를 누르면 언제든 조작법을 확인할 수 있어요.
2. 다리 오른쪽의 청록색 승강장에서 **F**를 누르세요. 운행 중이면 다음 객차가 도착할 때 탑승합니다.
3. 객차에서 **1~6**으로 내릴 역을 선택하세요. 직접 날아가려면 **Space**로 뛰어내린 뒤 공중에서 **Space**를 한 번 더 누르세요.

| 조작 | 동작 |
| --- | --- |
| **W A S D** · **Shift** | 이동 · 달리기 |
| **Space** | 점프 또는 객차에서 뛰어내리기 · 공중에서 천 펼치기와 접기 |
| **Q** · **E** | 비행 중 하강 · 상승 |
| **마우스 오른쪽 드래그** · **휠** | 시점 회전 · 거리 조절 |
| **F** · **1~6** | 케이블카 승하차 · 하차역 선택 |
| **B** | 풍등 배 관람 시작과 종료 |
| **T** · **F9** | 드론 관람 시작과 종료 · 스크린샷 저장 |
| **R** · **Home** | 마지막 길로 복귀 · 첫 다리로 복귀 |
| **M** · **P** | 소리 전환 · 일시 정지 |
| **F2** · **F11** | 렌더링 해상도 변경 · 전체 화면 전환 |
| **H** · **Esc** | 조작 안내 · 메인 화면 |

웹에서는 오른쪽 위 버튼으로 전체 화면을 전환할 수 있습니다.

웹에서는 오른쪽 위 버튼으로 전체 화면을 전환할 수 있습니다.

웹에서는 오른쪽 위 버튼으로 전체 화면을 전환할 수 있습니다.

## 도시의 풍경

| [![빛의 도시](photos/web/01.jpg)](photos/web/01.jpg) | [![금빛 다리](photos/web/02.jpg)](photos/web/02.jpg) |
| :---: | :---: |
| **빛의 도시** | **금빛 다리** |
| [![첫 승강장](photos/web/03.jpg)](photos/web/03.jpg) | [![케이블카에서 내려다본 야경](photos/web/04.jpg)](photos/web/04.jpg) |
| **첫 승강장** | **케이블카에서 내려다본 야경** |
| [![아치 사이로 활공](photos/web/05.jpg)](photos/web/05.jpg) | [![지붕을 스치는 비행](photos/web/06.jpg)](photos/web/06.jpg) |
| **아치 사이로 활공** | **지붕을 스치는 비행** |
| [![언덕길 착지](photos/web/07.jpg)](photos/web/07.jpg) | [![꽃이 핀 골목](photos/web/08.jpg)](photos/web/08.jpg) |
| **언덕길 착지** | **꽃이 핀 골목** |
| [![다리와 나선길의 교차점](photos/web/09.jpg)](photos/web/09.jpg) | [![나선탑 위에서](photos/web/10.jpg)](photos/web/10.jpg) |
| **다리와 나선길의 교차점** | **나선탑 위에서** |
| [![안개 속 뱃사공](photos/web/11.jpg)](photos/web/11.jpg) | [![풍등을 따라](photos/web/12.jpg)](photos/web/12.jpg) |
| **안개 속 뱃사공** | **풍등을 따라** |

C++ · Rust · WebAssembly · WebGL 2 · Direct3D 11　|　[Pretendard](https://github.com/orioncactus/pretendard) · [OFL 1.1](OFL.txt)
