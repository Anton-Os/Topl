# Building

Build and Install most recent version of Rasteron project:
https://github.com/Anton-Os/Rasteron.git

Configure Topl project in CMake, set cache variable Rasteron_Install_Path to the install directory used in the Rasteron project above.

Navigate to the Topl build directory and invoke the commands:

1. cmake .
2. cmake --build . --target Assimp
3. cmake --build .

### Submodules

Run `git submodule update --init` before configuring. Geometron and Soundscape are compiled by the Topl build from their submodule sources, nothing is generated or installed inside of either submodule:

- **Geometron** becomes GEOLIB (core meshes and constructs, the form plugin, and the model plugin when Assimp is found). Every C++ source in Topl reads `support/geometron_def.h` first through a forced include, so the Geometron headers see the same definitions everywhere.
- **Soundscape** becomes SDLIB when `SUPPORT_AUDIO` is on, built against the miniaudio and kissfft commits that Topl fetches. Its `support_def.h` is generated into `generated/Soundscape` inside the build directory. The modern demos link it through MRTLIB.