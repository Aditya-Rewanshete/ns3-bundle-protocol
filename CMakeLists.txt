# ns-3 Bundle Protocol Module (RFC 5050 / DTN)
# Compatible with ns-3.39+ (cmake-based build system)

set(source_files
    model/bp-endpoint-id.cc
    model/bp-sdnv.cc
    model/bp-header.cc
    model/bp-bundle.cc
    model/bp-bundle-store.cc
    model/bp-cla.cc
    model/bp-cla-udp.cc
    model/bp-cla-tcp.cc
    model/bp-cla-ltp.cc
    model/bp-routing-base.cc
    model/bp-cgr-adapter.cc
    model/bp-agent.cc
    helper/bp-helper.cc
)

set(header_files
    model/bp-endpoint-id.h
    model/bp-sdnv.h
    model/bp-header.h
    model/bp-bundle.h
    model/bp-bundle-store.h
    model/bp-cla.h
    model/bp-cla-udp.h
    model/bp-cla-tcp.h
    model/bp-cla-ltp.h
    model/bp-routing-base.h
    model/bp-cgr-adapter.h
    model/bp-agent.h
    helper/bp-helper.h
)

build_lib(
    LIBNAME bundle-protocol
    SOURCE_FILES ${source_files}
    HEADER_FILES ${header_files}
    LIBRARIES_TO_LINK
        ${libcore}
        ${libnetwork}
        ${libinternet}
        ${libapplications}
        ${libpoint-to-point}
        ${libcsma}
        ${libns3-cgr}
)


