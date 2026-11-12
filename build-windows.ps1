# Windows build (Visual Studio 2022 with "Desktop development with C++" and CMake).
#   .\build-windows.ps1            -> Release
#   .\build-windows.ps1 Debug      -> Debug
param([string]$Config = "Release")
cmake -S . -B build -A x64
cmake --build build --config $Config --target InternetReverbExplorer_VST3 InternetReverbExplorer_Standalone -j 4
Write-Host "VST3: build\InternetReverbExplorer_artefacts\$Config\VST3\Internet Reverb Explorer.vst3"
