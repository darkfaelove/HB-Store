set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(THREADS_PREFER_PTHREAD_FLAG ON)
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
# Upstream Jansson forces PIC even for static libraries. ARM GOT relocations
# from that mode are unsupported by vita-elf-create, so build it non-PIC.
set(JANSSON_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(JANSSON_EXAMPLES OFF CACHE BOOL "" FORCE)
set(JANSSON_WITHOUT_TESTS ON CACHE BOOL "" FORCE)
FetchContent_Declare(jansson
    URL https://github.com/akheron/jansson/releases/download/v2.15.1/jansson-2.15.1.tar.gz
    URL_HASH SHA256=0c7114dc0b2d22a670724a1f95922029d7077c19dbf79a584cb8084d2f267f2f)
FetchContent_MakeAvailable(jansson)
set_target_properties(jansson PROPERTIES POSITION_INDEPENDENT_CODE FALSE)

set(TRANSPORT_LIBS curl mbedtls mbedx509 mbedcrypto z zstd pthread
    SceNet_stub SceNetCtl_stub SceSysmodule_stub SceRtc_stub
    SceKernelThreadMgr_stub SceKernelModulemgr_stub SceSysmem_stub
    SceIofilemgr_stub SceProcessmgr_stub SceLibKernel_stub)

add_executable(hbstore main.cpp catalog.cpp jobs.cpp transport.cpp)
target_include_directories(hbstore PRIVATE . ../include)
target_compile_options(hbstore PRIVATE -Wall -Wextra -Werror=return-type -O2)
target_link_libraries(hbstore PRIVATE jansson vita2d png jpeg freetype
    SceGxm_stub SceDisplay_stub SceCtrl_stub SceTouch_stub
    ScePgf_stub ScePvf_stub SceCommonDialog_stub SceAppMgr_stub taihen_stub ${TRANSPORT_LIBS} m)

# This helper has a private, statically linked curl/Mbed TLS implementation.
# It does not import or hook SceHttp, SceSsl, or ScePaf.
add_executable(hbstore_shell shell_worker.cpp jobs.cpp transport.cpp)
target_include_directories(hbstore_shell PRIVATE .)
target_compile_options(hbstore_shell PRIVATE -Wall -Wextra -O2 -fno-rtti)
target_link_options(hbstore_shell PRIVATE -nostartfiles -Wl,-e,module_start
    -Wl,--wrap=_exit -Wl,--wrap=sceKernelExitProcess
    -Wl,--gc-sections -Wl,-u,module_stop)
target_link_libraries(hbstore_shell PRIVATE SceAppMgr_stub ${TRANSPORT_LIBS})

set(HBSTORE_APP_ELF_FLAGS "${VITA_ELF_CREATE_FLAGS}")
vita_create_self(hbstore_shell.suprx hbstore_shell UNSAFE
    CONFIG ${CMAKE_CURRENT_SOURCE_DIR}/shell_exports.yml)
set(VITA_ELF_CREATE_FLAGS "${HBSTORE_APP_ELF_FLAGS}")
vita_create_self(hbstore.self hbstore UNSAFE)
file(GLOB HBSTORE_LICENSE_PATHS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/licenses/*")
set(HBSTORE_LICENSE_FILES "")
foreach(LICENSE_PATH IN LISTS HBSTORE_LICENSE_PATHS)
    get_filename_component(LICENSE_NAME "${LICENSE_PATH}" NAME)
    list(APPEND HBSTORE_LICENSE_FILES "${LICENSE_PATH}" "licenses/${LICENSE_NAME}")
endforeach()
vita_create_vpk(HBStore-0.2.0-alpha.vpk HBST00001 hbstore.self
    VERSION 00.20 NAME "HB Store (Homebrew Store)"
    FILE ${CMAKE_CURRENT_BINARY_DIR}/hbstore_shell.suprx module/hbstore_shell.suprx
         ${CMAKE_CURRENT_SOURCE_DIR}/../sce_sys/icon0.png sce_sys/icon0.png
         ${CMAKE_CURRENT_SOURCE_DIR}/../sce_sys/livearea/contents/bg0.png sce_sys/livearea/contents/bg0.png
         ${CMAKE_CURRENT_SOURCE_DIR}/../sce_sys/livearea/contents/default_gate.png sce_sys/livearea/contents/default_gate.png
         ${CMAKE_CURRENT_SOURCE_DIR}/../sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
         ${CMAKE_CURRENT_SOURCE_DIR}/../LICENSE LICENSE
         ${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY.md THIRD_PARTY.md
         ${HBSTORE_LICENSE_FILES})
add_dependencies(HBStore-0.2.0-alpha.vpk-vpk hbstore_shell.suprx-self)
