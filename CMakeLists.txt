cmake_minimum_required(VERSION 3.10)

if(DEFINED ENV{VITASDK} AND NOT PC_BUILD)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
endif()

project(kordex C)
set(CMAKE_C_STANDARD 11)
file(GLOB SRC src/*.c)

if(VITA)
  include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
  set(VITA_APP_NAME "Kordex")
  set(VITA_TITLEID  "KRDX00001")
  set(VITA_VERSION  "01.00")
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -ffast-math -Wall -Wno-unused-parameter -Wno-misleading-indentation")
  add_executable(kordex ${SRC})
  target_link_libraries(kordex
    SDL2
    vitaGL vitashark SceShaccCg_stub mathneon SceShaccCgExt taihen_stub
    SceDisplay_stub SceCtrl_stub SceAudio_stub SceAudioIn_stub SceSysmodule_stub SceGxm_stub
    SceCommonDialog_stub SceAppMgr_stub SceAppUtil_stub SceTouch_stub SceHid_stub SceMotion_stub
    SceIme_stub ScePower_stub SceKernelDmacMgr_stub SceVshBridge_stub
    stdc++ m)
  vita_create_self(eboot.bin kordex UNSAFE)
  vita_create_vpk(kordex.vpk ${VITA_TITLEID} eboot.bin
    VERSION ${VITA_VERSION}
    NAME ${VITA_APP_NAME}
    FILE sce_sys/icon0.png sce_sys/icon0.png
    FILE sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
    FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
    FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
  )
else()
  # PC build (Linux / macOS / Windows with SDL2)
  find_package(SDL2 REQUIRED)
  add_executable(kordex ${SRC})
  target_include_directories(kordex PRIVATE ${SDL2_INCLUDE_DIRS})
  target_link_libraries(kordex ${SDL2_LIBRARIES} m)
endif()
