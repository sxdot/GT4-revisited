# A local developer bundle lets Launch Services deliver Discord invites
# and ttr:// links. Keep the command-line binary for tools and tests.
set(tt_iconset "${tt_overlay}/ttr.iconset")
set(tt_icns "${tt_overlay}/ttr.icns")
set(tt_icons)
foreach(size IN ITEMS 16 32 128 256 512)
    math(EXPR twice "${size} * 2")
    list(APPEND tt_icons
        COMMAND sips -z ${size} ${size} "${tt_icon}" --out "${tt_iconset}/icon_${size}x${size}.png"
        COMMAND sips -z ${twice} ${twice} "${tt_icon}" --out "${tt_iconset}/icon_${size}x${size}@2x.png")
endforeach()
add_custom_command(OUTPUT "${tt_icns}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${tt_iconset}"
    ${tt_icons}
    COMMAND iconutil -c icns "${tt_iconset}" -o "${tt_icns}"
    DEPENDS "${tt_icon}" VERBATIM)
string(REGEX MATCH "^[0-9]+[.][0-9]+[.][0-9]+" tt_bundle_version "${GT4R_VERSION}")
configure_file("${tt_root}/packaging/Info.plist.in" "${tt_overlay}/Info.plist" @ONLY)
set(tt_bundle "${CMAKE_CURRENT_BINARY_DIR}/Tourist Trophy R-Spec.app")
add_custom_target(ttr_app
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${tt_bundle}/Contents/MacOS" "${tt_bundle}/Contents/Resources"
    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:ttr>" "${tt_bundle}/Contents/MacOS/ttr"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${tt_overlay}/Info.plist" "${tt_bundle}/Contents/Info.plist"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${tt_icns}" "${tt_bundle}/Contents/Resources/ttr.icns"
    COMMAND codesign --force --sign - "${tt_bundle}"
    DEPENDS ttr "${tt_icns}" VERBATIM)
