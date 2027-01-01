# Run by the target detip_switch_nro (cmake/Platform/NintendoSwitch.cmake): gathers in PACKED what goes into the .nro, out of the
# folder BIN the program was built in. Of the shaders only what the console loads: the compiled ones and their descriptions.
file(REMOVE_RECURSE "${PACKED}")
file(COPY "${BIN}/data" DESTINATION "${PACKED}")
file(COPY "${BIN}/shaders" DESTINATION "${PACKED}" FILES_MATCHING PATTERN "*.dksh" PATTERN "*.meta")
