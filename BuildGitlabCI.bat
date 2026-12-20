echo "running scripts in the build job"
echo %CI_BUILDS_DIR%
cd Bz
7z x WTL91_5321_Final.zip -o"WTL91_5321_Final"
dos2unix atlscrl.h.patch
cd WTL91_5321_Final
dos2unix include\atlscrl.h
patch -p1 -l --binary < ..\atlscrl.h.915321.patch
unix2dos include\atlscrl.h
cd ..
md build
cd build
cmake -G "Visual Studio 16 2019" -A win32 -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DBUILD_SHARED_LIBS=OFF  -D CMAKE_CXX_FLAGS_RELEASE:STRING="/MT /Os /GF /GL /I%CI_BUILDS_DIR%\Bz\WTL91_5321_Final\Include" ..
cmake --build . --config Release
cd ..
md build64
cd build64
cmake -G "Visual Studio 16 2019" -A x64 -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DBUILD_SHARED_LIBS=OFF  -D CMAKE_CXX_FLAGS_RELEASE:STRING="/MT /Os /GF /GL /I%CI_BUILDS_DIR%\Bz\WTL91_5321_Final\Include" ..
cmake --build . --config Release
cd ..
cd nsis
makensis.exe /X"SetCompressor /SOLID lzma" /X"OutFile BzTest.exe" setupTest.nsi
