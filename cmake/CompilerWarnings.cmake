# Strict warnings, applied to the project's own targets only.
function(pre_set_warnings target)
  if(MSVC)
    set(warnings /W4 /permissive-)
    if(PRE_WARNINGS_AS_ERRORS)
      list(APPEND warnings /WX)
    endif()
  else()
    set(warnings -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
      -Wdouble-promotion -Wold-style-cast -Wnon-virtual-dtor -Woverloaded-virtual
      -Wimplicit-fallthrough)
    if(PRE_WARNINGS_AS_ERRORS)
      list(APPEND warnings -Werror)
    endif()
  endif()
  target_compile_options(${target} PRIVATE ${warnings})
endfunction()
