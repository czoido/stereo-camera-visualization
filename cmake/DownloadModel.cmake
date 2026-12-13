set(revision 4472b7362082ad9968fee890ca0f1e5aca36b93d)
set(hash fcf51f1b230362b28690bb9d1809bf0431f29cad20534e3f589bd7285547f20d)
set(model "${CMAKE_CURRENT_LIST_DIR}/../models/depth-anything-v2-small.onnx")
file(DOWNLOAD
    "https://huggingface.co/onnx-community/depth-anything-v2-small/resolve/${revision}/onnx/model_quantized.onnx"
    "${model}" EXPECTED_HASH "SHA256=${hash}" TLS_VERIFY ON SHOW_PROGRESS
)
message(STATUS "Verified Depth Anything V2 Small at ${model}")
