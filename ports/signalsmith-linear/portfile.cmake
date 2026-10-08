set(VCPKG_BUILD_TYPE release)  # header-only
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO Signalsmith-Audio/linear
    REF "${VERSION}"
    SHA512 f3b5fcaa41576ccdddb773a59b2e3e81d4fbe49e88befafc36706aee98bf81e79dfbb42dc0c9fc11e94b14c8ab44c1f4f82382d08eb0735577e32b30a484548d
    HEAD_REF main
)
file(GLOB headers "${SOURCE_PATH}/*.h")
file(INSTALL ${headers} "${SOURCE_PATH}/platform" DESTINATION "${CURRENT_PACKAGES_DIR}/include/signalsmith-linear")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.txt")
