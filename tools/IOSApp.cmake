# Same signing options and asset catalog layout as the engine.
set(TTR_IOS_TEAM "" CACHE STRING "Apple development team ID that signs the iOS app (empty: unsigned)")
set(TTR_IOS_BUNDLE_ID "" CACHE STRING "Bundle identifier of a signed iOS build, e.g. com.example.ttr")
# Another generator (CI's Ninja check) compiles and links the app unsigned and without its icon: only Xcode signs it and
# compiles the asset catalog.
if(NOT CMAKE_GENERATOR STREQUAL "Xcode" AND NOT TTR_IOS_TEAM STREQUAL "")
  message(FATAL_ERROR "A signed iOS build needs the Xcode generator (-G Xcode)")
endif()
if(TTR_IOS_TEAM STREQUAL "")
  set(_ios_bundle_id org.ttrspec.ttr)
  set_target_properties(ttr PROPERTIES XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED NO)
elseif(TTR_IOS_BUNDLE_ID STREQUAL "")
  message(FATAL_ERROR "TTR_IOS_TEAM is set: also set TTR_IOS_BUNDLE_ID to an identifier of your own")
else()
  set(_ios_bundle_id ${TTR_IOS_BUNDLE_ID})
  set_target_properties(ttr PROPERTIES
    XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
    XCODE_ATTRIBUTE_DEVELOPMENT_TEAM ${TTR_IOS_TEAM})
endif()
if(CMAKE_GENERATOR STREQUAL "Xcode")
  # An asset catalog with the single 1024 px icon, packaging/icon.png (Xcode makes every size from it). It is a directory
  # source, so it is written at configure time; Xcode's actool compiles it.
  set(_xcassets ${CMAKE_BINARY_DIR}/ttr-ios.xcassets)
  configure_file(${tt_root}/packaging/icon.png ${_xcassets}/AppIcon.appiconset/icon.png COPYONLY)
  file(WRITE ${_xcassets}/Contents.json "{\"info\": {\"author\": \"xcode\", \"version\": 1}}\n")
  file(WRITE ${_xcassets}/AppIcon.appiconset/Contents.json
    "{\"images\": [{\"filename\": \"icon.png\", \"idiom\": \"universal\", \"platform\": \"ios\",\n"
    "  \"size\": \"1024x1024\"}],\n"
    " \"info\": {\"author\": \"xcode\", \"version\": 1}}\n")
  target_sources(ttr PRIVATE ${_xcassets})
  set_source_files_properties(${_xcassets} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()
set_target_properties(ttr PROPERTIES
  MACOSX_BUNDLE TRUE
  MACOSX_BUNDLE_INFO_PLIST ${tt_root}/packaging/Info-iOS.plist.in
  MACOSX_BUNDLE_GUI_IDENTIFIER ${_ios_bundle_id}
  MACOSX_BUNDLE_BUNDLE_NAME "Tourist Trophy R-Spec"
  MACOSX_BUNDLE_SHORT_VERSION_STRING ${GT4R_VERSION}
  MACOSX_BUNDLE_BUNDLE_VERSION ${GT4R_VERSION}
  XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER ${_ios_bundle_id}
  XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2" # iPhone, iPad
  XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon)
