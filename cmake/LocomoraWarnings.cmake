# SPDX-License-Identifier: Apache-2.0
#
# locomora_set_warnings(<target> [LENIENT])
#
# Applies a strict warning set. With LENIENT the target never gets -Werror and
# the noisiest conversion warnings are left off (used for Qt-generated code).

function(locomora_set_warnings target)
  cmake_parse_arguments(ARG "LENIENT" "" "" ${ARGN})

  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    if(LOCOMORA_WARNINGS_AS_ERRORS AND NOT ARG_LENIENT)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
    if(NOT ARG_LENIENT)
      target_compile_options(${target} PRIVATE -Wconversion -Wsign-conversion)
    endif()
    if(LOCOMORA_WARNINGS_AS_ERRORS AND NOT ARG_LENIENT)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()
