# Original Xbox - RXDK Build Guide
Xodi can be build on GNU/Linux or Windows operating systems.

First run you need to generate svn_rev.h:
```bash
chmod +x update_svn_rev.sh && ./update_svn_rev.sh
```

## Windows

### Visual Studio
We need to build static libraries first. Run cmake in order to download and configure needed libraries:
```powershell
cmake -S . -B build -G Ninja -DXODI_LIBRARIES_ONLY=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$env:ProgramData/RXDK/tools/cmake/RxdkToolchain.cmake"
```
Now compile static libraries:
```powershell
cmake --build build --parallel
```

Open `xbmc.sln`, select **Release | Xbox**, and choose
**Build Solution**. If everything went well, you should see executable inside `Xbox\Release\xbmc.xbe`.

## Linux
Xodi can be build in two ways. You can use RXDK CLI or CMake tool.

### RXDK CLI
Link the installed sample directory for the CLI project, then build from the repository root:
```bash
mkdir build
```
Creates a symbolic link to folder RXDK samples:
```bash
ln -sfnT "$HOME/.local/share/rxdk/samples/RxdkSamples/Common" build/rxdk-sample-common
```
Finally, compile Xodi with:
```bash
CCC_OVERRIDE_OPTIONS='# +-Wno-register' "$HOME/.local/share/rxdk/tools/Rxdk.Cli" build --project-root "$PWD" --configuration Debug
```

### CMake
Create and enter build folder:
```bash
mkdir build && cd build
```
Now run cmake to in order to download and configure needed libraries:
```bash
cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE=$HOME/.local/share/rxdk/tools/cmake/RxdkToolchain.cmake -DCMAKE_BUILD_TYPE=Debug ..
```
Finally, compile Xodi with:
```bash
cmake --build . --parallel $(nproc)
```

If everything went well you should have Xbox executable inside build folder called `default.xbe`
