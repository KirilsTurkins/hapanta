# Record the providers actually compiled into this platform's support archive.
# Extract names once when building the compiler. An application build never
# runs nm, reads a sidecar, or loads a provider to discover its availability.
if(apple)
    set(flags -g -U -j)
else()
    set(flags -g --defined-only --format=just-symbols)
endif()
execute_process(COMMAND "${nm}" ${flags} "${archive}"
    OUTPUT_VARIABLE symbols COMMAND_ERROR_IS_FATAL ANY)
string(REGEX MATCHALL "\n_?hp_(grant|std|pair)_[A-Za-z0-9_]+" exports "\n${symbols}")
list(TRANSFORM exports REPLACE "^\n_?" "")
list(REMOVE_DUPLICATES exports)
list(SORT exports)
foreach(required IN ITEMS hp_grant_files hp_grant_argv hp_grant_stdout)
    list(FIND exports "${required}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Incomplete provider index for ${archive}. Missing ${required}.")
    endif()
endforeach()
list(TRANSFORM exports PREPEND "\"")
list(TRANSFORM exports APPEND "\",")
list(JOIN exports "\n" lines)
file(CONFIGURE OUTPUT "${output}" CONTENT "${lines}\n" @ONLY NEWLINE_STYLE LF)
