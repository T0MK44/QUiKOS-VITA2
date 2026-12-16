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

set(VITA_STUB_DIR "${VITASDK}/arm-vita-eabi/lib")
set(CANDIDATE_STUBS
  SceSharedFb_stub
  SceAppMgr_stub
  SceCommonDialog_stub
  ScePgf_stub
  SceCtrl_stub
  SceTouch_stub
  ScePower_stub
  SceRtc_stub
  SceProcessmgr_stub
  SceDisplay_stub
  SceGxm_stub
  SceSysmodule_stub
)

set(VERIFIED_STUBS)
foreach(stub IN LISTS CANDIDATE_STUBS)
  if(EXISTS "${VITA_STUB_DIR}/lib${stub}.a")
    list(APPEND VERIFIED_STUBS ${stub})
  else()
    message(STATUS "Skipping missing stub library: lib${stub}.a")
  endif()
endforeach()

target_link_libraries(QUiKOS_Vita
  vita2d
  ${VERIFIED_STUBS}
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
