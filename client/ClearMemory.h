#pragma once
#ifdef _WIN32
#include <windows.h>
#else
#include <openssl/crypto.h>
#endif

namespace tee {
inline void ClearMemory(void *data,size_t size)
{
#ifdef _WIN32
    SecureZeroMemory(data,size);
#else
    OPENSSL_cleanse(data,size);
#endif
}
}
