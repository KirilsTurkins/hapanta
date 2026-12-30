file(SHA256 "${worker}" worker_sha)
set(bundle "hapanta.local/checks/tools/launcher/internal/bundle")
set(flags "-s -w -H=windowsgui -X=main.toolVersion=${release} -X=${bundle}.workerHash=${worker_sha}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env
    "GOWORK=${CMAKE_CURRENT_LIST_DIR}/../tools/launcher/go.work" GOPROXY=off GOTOOLCHAIN=local
    GOFLAGS= CGO_ENABLED=0 GOOS=windows GOARCH=amd64 GOAMD64=v1
    "${go}" build -trimpath -buildvcs=false -ldflags "${flags}" -o "${template}" ./tools/launcher
    COMMAND_ERROR_IS_FATAL ANY)
file(SHA256 "${template}" launcher_sha)
file(WRITE "${include}" "namespace hap::driver {\n"
    "inline constexpr char worker_digest[] = \"${worker_sha}\";\n"
    "inline constexpr char launcher_digest[] = \"${launcher_sha}\";\n}\n")
