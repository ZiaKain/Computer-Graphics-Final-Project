# Avoid parsing Clang's UTF-8 -v output through the Windows legacy code page.
# The normal C and C++ compiler ABI checks remain enabled.
set(CMAKE_C_VERBOSE_FLAG "")
set(CMAKE_CXX_VERBOSE_FLAG "")
