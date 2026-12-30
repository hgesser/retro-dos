// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// crypto_config.h: which parts of TF-PSA-Crypto we use, instead of
// psa/crypto_config.h. It belongs to Mbed TLS and does the calculations

#pragma once
#define TF_PSA_CRYPTO_CONFIG_VERSION 0x01000000

// ---- Encryption ----

#define PSA_WANT_ALG_CHACHA20_POLY1305      1   // fast without special instructions
#define PSA_WANT_ALG_GCM                    1
#define PSA_WANT_ALG_ECB_NO_PADDING         1   // for the random numbers
#define PSA_WANT_KEY_TYPE_CHACHA20          1
#define PSA_WANT_KEY_TYPE_AES               1

// ---- Checksums, keys from other keys ----

#define PSA_WANT_ALG_SHA_1                  1   // only to read old certificates
#define PSA_WANT_ALG_SHA_256                1
#define PSA_WANT_ALG_SHA_384                1
#define PSA_WANT_ALG_SHA_512                1
#define PSA_WANT_ALG_HMAC                   1
#define PSA_WANT_ALG_HKDF_EXTRACT           1
#define PSA_WANT_ALG_HKDF_EXPAND            1
#define PSA_WANT_ALG_TLS12_PRF              1
#define PSA_WANT_KEY_TYPE_HMAC              1
#define PSA_WANT_KEY_TYPE_DERIVE            1
#define PSA_WANT_KEY_TYPE_RAW_DATA          1

// ---- Common key, signatures ----

#define PSA_WANT_ALG_ECDH                   1
#define PSA_WANT_ALG_ECDSA                  1
#define PSA_WANT_ALG_RSA_PKCS1V15_SIGN      1
#define PSA_WANT_ALG_RSA_PSS                1
#define PSA_WANT_ECC_MONTGOMERY_255         1
#define PSA_WANT_ECC_SECP_R1_256            1
#define PSA_WANT_ECC_SECP_R1_384            1
#define PSA_WANT_ECC_SECP_R1_521            1
#define PSA_WANT_KEY_TYPE_ECC_PUBLIC_KEY    1
#define PSA_WANT_KEY_TYPE_ECC_KEY_PAIR_BASIC    1
#define PSA_WANT_KEY_TYPE_ECC_KEY_PAIR_IMPORT   1
#define PSA_WANT_KEY_TYPE_ECC_KEY_PAIR_EXPORT   1
#define PSA_WANT_KEY_TYPE_ECC_KEY_PAIR_GENERATE 1
#define PSA_WANT_KEY_TYPE_RSA_PUBLIC_KEY    1
#define PSA_WANT_KEY_TYPE_RSA_KEY_PAIR_BASIC    1   // it insists on this

// ---- The rest ----

#define MBEDTLS_PSA_CRYPTO_C
#define MBEDTLS_PSA_KEY_STORE_DYNAMIC
#define MBEDTLS_CTR_DRBG_C                      // makes many random numbers from few
#define MBEDTLS_PSA_DRIVER_GET_ENTROPY          // which come from retrodos.c
#define MBEDTLS_MD_C
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C
#define MBEDTLS_PK_PARSE_EC_EXTENDED
#define MBEDTLS_PK_PARSE_EC_COMPRESSED
#define MBEDTLS_ASN1_PARSE_C
#define MBEDTLS_ASN1_WRITE_C
#define MBEDTLS_BASE64_C
#define MBEDTLS_PEM_PARSE_C

#define MBEDTLS_HAVE_ASM
#define MBEDTLS_NO_UDBL_DIVISION                // GCC would need libgcc for it
#define MBEDTLS_ECP_NIST_OPTIM
#define MBEDTLS_HAVE_TIME
#define MBEDTLS_HAVE_TIME_DATE                  // certificates are only valid for
                                                // some time
#define MBEDTLS_PLATFORM_C
#define MBEDTLS_PLATFORM_MS_TIME_ALT            // see retrodos.c
#define MBEDTLS_PLATFORM_GMTIME_R_ALT
