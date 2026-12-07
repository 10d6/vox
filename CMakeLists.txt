cmake_minimum_required(VERSION 3.22)
project(vox LANGUAGES C CXX)   # C (and OBJC/OBJCXX on macOS) for the plugin build
if(APPLE)
  enable_language(OBJC OBJCXX)
endif()

add_subdirectory(synthkit)
include(CTest)

synthkit_add_synth(vox SOURCES src/Synth.cpp)

# Formant regression test: the fitted vowels must still land on Hillenbrand's formants.
# Native builds only (CI runs it in the native job).
if(NOT CMAKE_CROSSCOMPILING AND NOT SYNTHKIT_PLUGIN)
  add_executable(vox_formants tools/formant_check.cpp)
  target_compile_features(vox_formants PRIVATE cxx_std_20)
  add_test(NAME vox_formants COMMAND vox_formants)
endif()
if(NOT CMAKE_CROSSCOMPILING AND NOT SYNTHKIT_PLUGIN)
  # Level calibration of the raw voice model (src/dsp/levels.h); --check runs in CI.
  add_executable(vox_levels tools/calibrate_levels.cpp)
  target_compile_features(vox_levels PRIVATE cxx_std_20)
  add_test(NAME vox_levels COMMAND vox_levels --check)
endif()
if(NOT CMAKE_CROSSCOMPILING AND NOT SYNTHKIT_PLUGIN)
  # Resonance-tuning calibration (src/dsp/tuning.h); --check runs in CI.
  add_executable(vox_tuning tools/calibrate_tuning.cpp)
  target_compile_features(vox_tuning PRIVATE cxx_std_20)
  add_test(NAME vox_tuning COMMAND vox_tuning --check)
endif()
if(NOT CMAKE_CROSSCOMPILING AND NOT SYNTHKIT_PLUGIN)
  # Consonant level calibration (src/dsp/phoneme_levels.h); --check runs in CI.
  add_executable(vox_phonemes tools/calibrate_phonemes.cpp)
  target_compile_features(vox_phonemes PRIVATE cxx_std_20)
  add_test(NAME vox_phonemes COMMAND vox_phonemes --check)
endif()
