#pragma once

#include <d3dcommon.h>
#include <wrl/client.h>

// 失敗したら nullptr を返し、理由をデバッガーに出す。
Microsoft::WRL::ComPtr<ID3DBlob> compileShader(const char* source, const char* entry,
                                               const char* target);
