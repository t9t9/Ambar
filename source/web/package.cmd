@echo off
cd /d "%~dp0.."
copy /Y web\index.html build\public\index.html >nul
copy /Y fonts\Pretendard-Bold.otf build\public\Pretendard-Bold.otf >nul
copy /Y fonts\OFL.txt build\public\OFL.txt >nul
type nul >build\public\.nojekyll
call build\webtools\node_modules\.bin\esbuild.cmd web\city.js --minify --legal-comments=none --outfile=build\public\city.js || exit /b 1
call build\webtools\node_modules\.bin\esbuild.cmd web\city.css --minify --outfile=build\public\city.css || exit /b 1
