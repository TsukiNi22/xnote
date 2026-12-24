# libevent 2.1.12 on MinGW: evutil.c lowers _WIN32_WINNT to Windows XP before <iphlpapi.h>, whose declarations then miss
# their types with the current headers
#   cmake -DSOURCE_DIR=<libevent sources> -P patch-libevent.cmake (PATCH_COMMAND of the superbuild, safe to run twice)
set(file ${SOURCE_DIR}/evutil.c)
file(READ ${file} content)
string(REPLACE "#define _WIN32_WINNT 0x0501" "#define _WIN32_WINNT 0x0600" content "${content}")
string(FIND "${content}" "#define _WIN32_WINNT 0x0600" found)
if(found EQUAL -1)
    message(FATAL_ERROR "patch-libevent: ${file} changed, check the patch")
endif()
file(WRITE ${file} "${content}")
