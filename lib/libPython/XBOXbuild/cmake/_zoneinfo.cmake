add_python_module(_zoneinfo _zoneinfo.c)

# FATX can't store symlinks or names containing '+'.
find_program(RSYNC_EXECUTABLE rsync)
if(RSYNC_EXECUTABLE AND IS_DIRECTORY "/usr/share/zoneinfo")
    add_custom_command(TARGET _zoneinfo POST_BUILD
        COMMAND "${RSYNC_EXECUTABLE}" -rL --exclude=/posix --exclude=/right
                --exclude=/localtime "--exclude=*+*" /usr/share/zoneinfo/ "$<TARGET_FILE_DIR:_zoneinfo>/zoneinfo/"
        VERBATIM
    )
endif()
