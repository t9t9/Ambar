# ÁMBAR · City of Light · 빛의 도시

Run these commands from the source directory on Windows with Python 3, Rust, Git and Node.js on PATH. The build uses Emscripten 7.0.5. The generated site goes into build/public.

Windows에서 Python 3, Rust, Git, Node.js를 설치한 후 source 폴더에서 아래 명령을 실행하세요. 로컬 서버를 시작하면 http://127.0.0.1:8080/ 에서 플레이할 수 있습니다.

~~~bat
rustup target add wasm32-unknown-emscripten
git clone --depth 1 https://github.com/emscripten-core/emsdk.git build/emsdk
build\emsdk\emsdk.bat install 7.0.5
build\emsdk\emsdk.bat activate 7.0.5
npm install --prefix build/webtools esbuild@0.28.2 playwright@1.66.0
build-web.cmd
python -m http.server 8080 --bind 127.0.0.1 --directory build/public
~~~

Use ?lang=ko or ?lang=en to select the language. The game uses WebGL 2 and Web Audio. The build script extracts shared gameplay and shader code from src and shaders. Edit the originals and rebuild to update build/web.

언어는 ?lang=ko 또는 ?lang=en으로 선택합니다. 공용 게임 로직은 src, 재질은 shaders, 웹 렌더러와 메뉴는 web에 있습니다. build/web은 자동 생성됩니다.
