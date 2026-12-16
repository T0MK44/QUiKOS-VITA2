cmake_minimum_required(VERSION 3.10)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Please define VITASDK to point to your SDK path!")
  endif()
endif()

project(QUiKOS_Vita C)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "QUiK OS")
set(VITA_TITLEID  "QUIK00001")
set(VITA_VERSION  "01.00")

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -Wall")

add_executable(QUiKOS_Vita
  src/main.c
)

target_link_libraries(QUiKOS_Vita
  vita2d
  SceSharedFb_stub
  SceAppMgr_stub
  SceCommonDialog_stub
  SceFont_stub
  SceCtrl_stub
  SceTouch_stub
  ScePower_stub
  SceRtc_stub
  SceProcessmgr_stub
  SceDisplay_stub
  SceGxm_stub
  SceSysmodule_stub
  png
  z
  m
)

vita_create_self(QUiKOS_Vita.self QUiKOS_Vita UNSAFE)

set(VPK_ASSETS_ARGS)
if(EXISTS "${CMAKE_SOURCE_DIR}/assets")
  list(APPEND VPK_ASSETS_ARGS FILE assets assets)
endif()

vita_create_vpk(QUiKOS_Vita.vpk ${VITA_TITLEID} QUiKOS_Vita.self
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
  ${VPK_ASSETS_ARGS}
)
