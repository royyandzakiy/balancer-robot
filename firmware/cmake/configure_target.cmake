# cmake/configure_target.cmake
# configure_target(<target>) applies the host build's warning policy and sanitizers to one target.
# Per target, never add_compile_options(), so FetchContent'd GTest keeps its own flags.

function(configure_target target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    if(ENABLE_STRICT_COMPILER)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wdouble-promotion)
    if(ENABLE_STRICT_COMPILER)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
    if(ENABLE_SANITIZERS)
      target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
  endif()
endfunction()
