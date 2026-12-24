cmake_minimum_required(VERSION 3.24)
project(GuitarraSC VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(GSC_AVX2 "Compila para procesadores con AVX2 y FMA (Intel de 4.ª generación o Ryzen en adelante)" ON)
if(MSVC)
  add_compile_options(/utf-8 /bigobj)
  if(GSC_AVX2)
    add_compile_options(/arch:AVX2)
  endif()
else()
  add_compile_options(-Wno-deprecated-declarations -Wno-unknown-pragmas)
  if(GSC_AVX2)
    add_compile_options(-mavx2 -mfma)
  endif()
  if(MINGW)
    add_compile_options(-fms-extensions)
    add_link_options(-static)
  endif()
endif()

# --- JUCE -------------------------------------------------------------------
set(JUCE_MODULES_ONLY ON CACHE BOOL "" FORCE)
add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)
add_library(gsc_juce STATIC src/app/JuceModules.cpp)
target_compile_definitions(gsc_juce PUBLIC
  JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ASIO=1 JUCE_WASAPI=1 JUCE_DIRECTSOUND=0
  JUCE_USE_OGGVORBIS=0 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_USE_WINDOWS_MEDIA_FORMAT=0   # MP3 solo para las referencias del Igualador
  JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0
  JUCE_MODAL_LOOPS_PERMITTED=1)
target_compile_options(gsc_juce PRIVATE -w)
target_link_libraries(gsc_juce PRIVATE
  juce::juce_audio_processors juce::juce_audio_utils juce::juce_audio_devices juce::juce_audio_formats
  juce::juce_dsp juce::juce_gui_extra)
target_include_directories(gsc_juce PUBLIC third_party/JUCE/modules)
foreach(module core events data_structures graphics gui_basics gui_extra audio_basics audio_devices audio_formats
        audio_processors audio_utils dsp)
  target_compile_definitions(gsc_juce INTERFACE JUCE_MODULE_AVAILABLE_juce_${module}=1)
endforeach()
if(MINGW)
  # JUCE pide comsuppw con un pragma. Aquí no hace falta su contenido, solo que exista.
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/comsuppw.cpp" "extern \"C\" void gsc_comsuppw_placeholder() {}\n")
  add_library(comsuppw STATIC "${CMAKE_CURRENT_BINARY_DIR}/comsuppw.cpp")
  target_link_directories(gsc_juce PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(gsc_juce PUBLIC comsuppw winmm imm32 comctl32 shlwapi version ws2_32 wininet bcrypt
    dwmapi dxgi d2d1 dwrite d3d11 dcomp windowscodecs dxguid setupapi avrt oleacc rpcrt4 uuid winhttp secur32
    iphlpapi ksguid sapi)
endif()

# --- NeuralAmpModelerCore ----------------------------------------------------
set(NAM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/NeuralAmpModelerCore")
file(GLOB NAM_SOURCES CONFIGURE_DEPENDS "${NAM_ROOT}/NAM/*.cpp" "${NAM_ROOT}/NAM/wavenet/*.cpp")
# Biblioteca de objetos: las arquitecturas se registran con inicializadores estáticos y un .a las descartaría.
add_library(gsc_nam OBJECT ${NAM_SOURCES})
target_include_directories(gsc_nam SYSTEM PUBLIC "${NAM_ROOT}" "${NAM_ROOT}/NAM"
  "${NAM_ROOT}/Dependencies/eigen" "${NAM_ROOT}/Dependencies/nlohmann")
target_compile_definitions(gsc_nam PUBLIC NAM_ENABLE_A2_FAST NAM_SAMPLE_FLOAT)
if(NOT MSVC)
  target_compile_definitions(gsc_nam PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_compile_options(gsc_nam PRIVATE -O3 -fno-math-errno -ffp-contract=fast -w)
endif()

# --- Motor e interfaz ---------------------------------------------------------
file(GLOB GSC_SOURCES CONFIGURE_DEPENDS src/dsp/*.cpp src/engine/*.cpp src/ui/*.cpp)
add_library(gsc_core OBJECT ${GSC_SOURCES})
target_include_directories(gsc_core PUBLIC src PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(gsc_core PUBLIC GSC_VERSION="${PROJECT_VERSION}")
target_link_libraries(gsc_core PUBLIC gsc_juce gsc_nam)
target_precompile_headers(gsc_core PRIVATE <juce_gui_extra/juce_gui_extra.h> <juce_audio_utils/juce_audio_utils.h> <juce_dsp/juce_dsp.h>)

# --- Aplicación ----------------------------------------------------------------
add_executable(GuitarraSC WIN32 src/app/Main.cpp)
target_link_libraries(GuitarraSC PRIVATE gsc_core gsc_nam gsc_juce)
target_precompile_headers(GuitarraSC REUSE_FROM gsc_core)
if(WIN32)
  enable_language(RC)
  target_sources(GuitarraSC PRIVATE packaging/GuitarraSC.rc)
  set_source_files_properties(packaging/GuitarraSC.rc PROPERTIES
    COMPILE_DEFINITIONS "GSC_RC_VERSION=${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0;GSC_RC_TEXT=${PROJECT_VERSION}"
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/GuitarraSC.ico")
endif()

# --- VST3 ------------------------------------------------------------------------
add_library(GuitarraSC_VST3 MODULE src/plugin/Plugin.cpp
  third_party/JUCE/modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp)
target_link_libraries(GuitarraSC_VST3 PRIVATE gsc_core gsc_nam gsc_juce)
target_include_directories(GuitarraSC_VST3 PRIVATE third_party/JUCE/modules/juce_audio_processors_headless/format_types/VST3_SDK)
target_compile_definitions(GuitarraSC_VST3 PRIVATE
  JUCE_MODULE_AVAILABLE_juce_audio_plugin_client=1 JucePlugin_Build_VST3=1 JucePlugin_Build_VST=0 JucePlugin_Build_AU=0
  JucePlugin_Build_AUv3=0 JucePlugin_Build_AAX=0 JucePlugin_Build_Standalone=0 JucePlugin_Build_Unity=0
  JucePlugin_Build_LV2=0 JucePlugin_Enable_ARA=0
  JucePlugin_Name="GuitarraSC" JucePlugin_Desc="Procesador de guitarra" JucePlugin_Manufacturer="SC"
  JucePlugin_ManufacturerWebsite="" JucePlugin_ManufacturerEmail=""
  JucePlugin_ManufacturerCode=0x53634175 JucePlugin_PluginCode=0x47746153 JucePlugin_VSTUniqueID=0x47746153
  JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0
  JucePlugin_EditorRequiresKeyboardFocus=0 JucePlugin_Version=${PROJECT_VERSION} JucePlugin_VersionCode=0x000300
  JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_Vst3Category="Fx|Distortion|Guitar"
  JucePlugin_VSTNumMidiInputs=16 JucePlugin_VSTNumMidiOutputs=16)
set_target_properties(GuitarraSC_VST3 PROPERTIES PREFIX "" OUTPUT_NAME "GuitarraSC" SUFFIX ".vst3"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/GuitarraSC.vst3/Contents/x86_64-win")

# --- Pruebas -----------------------------------------------------------------------
enable_testing()
add_executable(gsc_tests tests/Tests.cpp)
target_link_libraries(gsc_tests PRIVATE gsc_core gsc_nam gsc_juce)
target_precompile_headers(gsc_tests REUSE_FROM gsc_core)
target_compile_definitions(gsc_tests PRIVATE GSC_NAM_MODELS="${NAM_ROOT}/example_models" GSC_NAM_AUDIO="${NAM_ROOT}/example_audio")
if(MINGW)
  # Las pruebas cuentan cualquier reserva de memoria hecha dentro del hilo de audio.
  target_link_options(gsc_tests PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc -Wl,--wrap=_aligned_malloc)
  target_compile_definitions(gsc_tests PRIVATE GSC_WRAP_MALLOC)
endif()
foreach(group dsp bloques nam motor presets caminos nuevos pedalera)
  add_test(NAME ${group} COMMAND gsc_tests ${group})
endforeach()
add_test(NAME interfaz COMMAND GuitarraSC --capturas "${CMAKE_CURRENT_BINARY_DIR}/capturas")
set_tests_properties(interfaz PROPERTIES TIMEOUT 90)

# Anfitrión mínimo que carga el VST3 ya compilado igual que un DAW. Lleva su propia copia de JUCE con el alojamiento activado.
add_library(gsc_juce_host STATIC EXCLUDE_FROM_ALL src/app/JuceModules.cpp)
target_compile_definitions(gsc_juce_host PUBLIC
  JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1
  JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_compile_options(gsc_juce_host PRIVATE -w)
target_link_libraries(gsc_juce_host PRIVATE juce::juce_audio_processors)
target_include_directories(gsc_juce_host PUBLIC third_party/JUCE/modules)
foreach(module core events data_structures graphics gui_basics gui_extra audio_basics audio_processors)
  target_compile_definitions(gsc_juce_host INTERFACE JUCE_MODULE_AVAILABLE_juce_${module}=1)
endforeach()
if(MINGW)
  target_link_directories(gsc_juce_host PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(gsc_juce_host PUBLIC comsuppw winmm imm32 comctl32 shlwapi version ws2_32 wininet bcrypt
    dwmapi dxgi d2d1 dwrite d3d11 dcomp windowscodecs dxguid setupapi oleacc rpcrt4 uuid secur32 iphlpapi sapi)
endif()
add_executable(gsc_vst3_host tests/Vst3Host.cpp)
target_link_libraries(gsc_vst3_host PRIVATE gsc_juce_host)
add_dependencies(gsc_vst3_host GuitarraSC_VST3)
add_test(NAME vst3 COMMAND gsc_vst3_host "${CMAKE_CURRENT_BINARY_DIR}/GuitarraSC.vst3" "${CMAKE_CURRENT_BINARY_DIR}/capturas")
set_tests_properties(vst3 PROPERTIES TIMEOUT 90)
