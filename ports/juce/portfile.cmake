# ponytail: Windows x64 only, no patches; JUCE's own install() + juceaide (built at configure time) to tools/juce.
set(VCPKG_BUILD_TYPE release)  # modules are sources, only juceaide is built
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO juce-framework/JUCE
    REF "${VERSION}"
    SHA512 f72b81315829b7703e0fa82812a0f13ae9eae94840949d825647da0fddccb867dc2c2e79a5c0b3b10f5f0da12f9cdf2ba735562f8b99a6f01a9b63339d963494
    HEAD_REF master
)
vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DJUCE_INSTALL_DESTINATION=share/juce
        -DJUCE_TOOL_INSTALL_DIR=tools/juce
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup()  # rewrites the LV2 helper's bin/ path to tools/juce/
file(RENAME "${CURRENT_PACKAGES_DIR}/bin/JUCE-${VERSION}" "${CURRENT_PACKAGES_DIR}/tools/juce/JUCE-${VERSION}")
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/bin")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.md")
