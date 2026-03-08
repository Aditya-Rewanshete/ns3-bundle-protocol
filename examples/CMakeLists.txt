build_lib_example(
    NAME bp-advanced-topology
    SOURCE_FILES bp-advanced-topology.cc
    LIBRARIES_TO_LINK ${libbundle-protocol} ${libpoint-to-point}
)

build_lib_example(
    NAME bp-mixed-cla
    SOURCE_FILES bp-mixed-cla.cc
    LIBRARIES_TO_LINK ${libbundle-protocol} ${libcsma} ${libpoint-to-point}
)

build_lib_example(
    NAME bp-custody-expiration
    SOURCE_FILES bp-custody-expiration.cc
    LIBRARIES_TO_LINK ${libbundle-protocol}
)
