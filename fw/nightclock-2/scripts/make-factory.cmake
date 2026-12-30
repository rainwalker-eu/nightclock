# Build one ELF holding the bootloader and the application, for programming a
# blank board in a single step over SWD:
#
#   cmake -DBOOT_ELF=<bootloader .elf> -DAPP_BIN=<application .bin>
#         -DOUT=<factory .elf> -DOBJCOPY=<arm-none-eabi-objcopy>
#         -DLD_SCRIPT=<factory.ld> -P make-factory.cmake
#
# Both images go in as raw binary blobs at their flash addresses, so the result
# has proper loadable segments but no debug information — debug the application
# and the bootloader from their own ELF files.

foreach(var BOOT_ELF APP_BIN OUT OBJCOPY LD_SCRIPT)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "make-factory: ${var} not set")
    endif()
endforeach()

if(NOT EXISTS "${BOOT_ELF}")
    message(STATUS "Factory image skipped: bootloader not built (${BOOT_ELF})")
    return()
endif()

get_filename_component(tool_dir "${OBJCOPY}" DIRECTORY)
get_filename_component(tool_name "${OBJCOPY}" NAME)
string(REPLACE "objcopy" "ld" ld_name "${tool_name}")
if(tool_dir)
    set(LD "${tool_dir}/${ld_name}")
else()
    set(LD "${ld_name}")
endif()

get_filename_component(out_dir "${OUT}" DIRECTORY)
set(work "${out_dir}/factory")
file(MAKE_DIRECTORY "${work}")

function(run)
    execute_process(COMMAND ${ARGN} WORKING_DIRECTORY "${work}" RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "make-factory: command failed: ${ARGN}")
    endif()
endfunction()

run("${OBJCOPY}" -O binary "${BOOT_ELF}" boot.bin)
file(COPY_FILE "${APP_BIN}" "${work}/app.bin")

# Raw binary -> relocatable object with the data in a named section.
run("${OBJCOPY}" -I binary -O elf32-littlearm
    --rename-section .data=.boot,alloc,load,readonly,code,contents boot.bin boot.o)
run("${OBJCOPY}" -I binary -O elf32-littlearm
    --rename-section .data=.app,alloc,load,readonly,code,contents app.bin app.o)

run("${LD}" -T "${LD_SCRIPT}" boot.o app.o -o "${OUT}")
message(STATUS "Factory image: ${OUT}")
