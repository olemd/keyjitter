cmake_minimum_required(VERSION 3.13)
set(PICO_BOARD adafruit_feather_rp2040_usb_host CACHE STRING "Target board")
include(FetchContent)

# Pinned versions. Point PICO_SDK_PATH / PICO_PIO_USB_PATH at local copies to skip the download.
if(NOT PICO_PIO_USB_PATH)
  FetchContent_Declare(pico_pio_usb
    GIT_REPOSITORY https://github.com/sekigon-gonnoc/Pico-PIO-USB
    GIT_TAG 619cbf2d22bb07fe57a8c728c0a3d17b055db9d3)
  FetchContent_GetProperties(pico_pio_usb)
  if(NOT pico_pio_usb_POPULATED)
    FetchContent_Populate(pico_pio_usb)
  endif()
  set(PICO_PIO_USB_PATH ${pico_pio_usb_SOURCE_DIR})
endif()
if(NOT PICO_SDK_PATH AND DEFINED ENV{PICO_SDK_PATH})
  set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
endif()
if(NOT PICO_SDK_PATH)
  FetchContent_Declare(pico_sdk
    GIT_REPOSITORY https://github.com/raspberrypi/pico-sdk
    GIT_TAG 2.1.1 GIT_SHALLOW TRUE GIT_SUBMODULES lib/tinyusb GIT_SUBMODULES_RECURSE FALSE)
  FetchContent_GetProperties(pico_sdk)
  if(NOT pico_sdk_POPULATED)
    FetchContent_Populate(pico_sdk)
  endif()
  set(PICO_SDK_PATH ${pico_sdk_SOURCE_DIR})
endif()

include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(keyjitter C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(keyjitter src/main.c src/sched.c src/descriptors.c)
target_include_directories(keyjitter PRIVATE src)
target_compile_options(keyjitter PRIVATE -Wall -Wextra)
target_link_libraries(keyjitter PRIVATE pico_stdlib pico_multicore pico_rand
  tinyusb_device tinyusb_host tinyusb_pico_pio_usb)

# Forward every -DKJ_*=value to the compiler.
get_cmake_property(vars CACHE_VARIABLES)
foreach(v ${vars})
  if(v MATCHES "^KJ_")
    target_compile_definitions(keyjitter PRIVATE ${v}=${${v}})
  endif()
endforeach()
pico_add_extra_outputs(keyjitter)
