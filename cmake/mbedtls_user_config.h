#pragma once
// Appended to Mbed TLS's default configuration (MBEDTLS_USER_CONFIG_FILE, CMakeLists.txt):
// libdatachannel's DTLS transport calls mbedtls_ssl_conf_dtls_srtp_protection_profiles.
#define MBEDTLS_SSL_DTLS_SRTP
