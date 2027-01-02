// The little of Windows' CNG that co-op's direct path uses (src/hal/coop_path.cpp): AES-128-GCM and random bytes.
// src/platform/macos/crypt_mac.cpp
#pragma once
#include "platform/macos/win32.h"
typedef struct BCryptKey* BCRYPT_KEY_HANDLE;
typedef void* BCRYPT_ALG_HANDLE;
typedef struct
{
    PUCHAR pbNonce; ULONG cbNonce;
    PUCHAR pbAuthData; ULONG cbAuthData;
    PUCHAR pbTag; ULONG cbTag;
} BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO;
#define BCRYPT_INIT_AUTH_MODE_INFO(i) memset(&(i), 0, sizeof(i))
#define BCRYPT_USE_SYSTEM_PREFERRED_RNG 2
#define BCRYPT_AES_ALGORITHM L"AES"
#define BCRYPT_CHAINING_MODE L"ChainingMode"
#define BCRYPT_CHAIN_MODE_GCM L"ChainingModeGCM"
LONG BCryptGenRandom(BCRYPT_ALG_HANDLE, PUCHAR to, ULONG n, ULONG flags);
LONG BCryptOpenAlgorithmProvider(BCRYPT_ALG_HANDLE* a, LPCWSTR id, LPCWSTR, ULONG);
LONG BCryptSetProperty(BCRYPT_ALG_HANDLE, LPCWSTR, PUCHAR, ULONG, ULONG);
LONG BCryptGenerateSymmetricKey(BCRYPT_ALG_HANDLE, BCRYPT_KEY_HANDLE* key, PUCHAR, ULONG, PUCHAR secret, ULONG n, ULONG);
LONG BCryptDestroyKey(BCRYPT_KEY_HANDLE);
LONG BCryptEncrypt(BCRYPT_KEY_HANDLE, PUCHAR in, ULONG n, void* info, PUCHAR, ULONG, PUCHAR out, ULONG room, ULONG* got, ULONG);
LONG BCryptDecrypt(BCRYPT_KEY_HANDLE, PUCHAR in, ULONG n, void* info, PUCHAR, ULONG, PUCHAR out, ULONG room, ULONG* got, ULONG);
