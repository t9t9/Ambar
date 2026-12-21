@echo off
setlocal
cd /d "%~dp0"
if not exist Ambar.exe call build.cmd
if not exist Ambar.exe exit /b 1
if not exist shots mkdir shots
if not exist build mkdir build
where.exe ffmpeg >nul 2>nul || (echo FFmpeg is required to record a preview. & exit /b 1)
Ambar.exe --film | ffmpeg -hide_banner -loglevel error -y -f rawvideo -pixel_format rgba -video_size 1600x900 -framerate 30 -i pipe:0 -an -c:v libx264 -preset fast -crf 18 -pix_fmt yuv420p build\movie.mp4
if errorlevel 1 exit /b 1
findstr /c:"660 frames complete." Ambar.log >nul || exit /b 1
ffmpeg -hide_banner -loglevel error -y -i build\movie.mp4 -f s16le -ar 48000 -ac 2 -i build\preview.pcm -af "afade=t=out:st=21:d=1" -c:v copy -c:a aac -b:a 192k -movflags +faststart shots\Ambar.mp4
if errorlevel 1 exit /b 1
echo Saved: shots\Ambar.mp4
