# project(print)

# add_library(${PROJECT_NAME} INTERFACE)

# set(INCLUDES
#     ${CMAKE_CURRENT_SOURCE_DIR}
# )

# file(GLOB PRINT_SOURCES CONFIGURE_DEPENDS
#     "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
# )

# target_sources(${PROJECT_NAME} INTERFACE ${PRINT_SOURCES})
# target_include_directories(${PROJECT_NAME} INTERFACE ${INCLUDES})

# set(WRAPPED_FUNCTIONS
#     #
#     # used by our firmware, implementations provided:
#     #
#     "fflush"
#     "printf"
#     "putc"
#     "putchar"
#     "puts"
#     "snprintf"
#     "vsnprintf"
#     "fgetc"
#     "getc"
#     "getchar"
#     "fgets"
#     "ungetc"
#     #
#     # no implementation provided. considered hazardous, intentionally cause an error if the following are used:
#     #
#     "setbuf"
#     "setvbuf"
#     "fprintf"
#     "vfprintf"
#     "vprintf"
#     "fputc"
#     "fputs"
#     "sprintf"
#     "asprintf"
#     "vasprintf"
#     "asiprintf"
#     "asniprintf"
#     "asnprintf"
#     "diprintf"
#     "fiprintf"
#     "iprintf"
#     "siprintf"
#     "sniprintf"
#     "vasiprintf"
#     "vasniprintf"
#     "vasnprintf"
#     "vdiprintf"
#     "vfiprintf"
#     "viprintf"
#     "vsiprintf"
#     "vsniprintf"
#     #
#     # not considered hazardous, just unimplemented:
#     #
#     "gets"
# )

# foreach(FUNCTION "fflush")
#     target_link_options(${PROJECT_NAME} INTERFACE "-Wl,--wrap,${FUNCTION}")
# endforeach()

target_link_options(flipperone-mcu-firmware PUBLIC "-Wl,--wrap,fflush")
