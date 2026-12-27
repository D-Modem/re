# re: the D-Modem fork of libre

[![part of D-Modem suite](https://raw.githubusercontent.com/D-Modem/brand/main/badges/d-modem-suite.svg)](https://github.com/D-Modem)

This repository is the D-Modem fork of [libre](https://github.com/baresip/re)
from baresip. libre is a C library for SIP, SDP, RTP, SRTP, STUN, TURN and
ICE, with async I/O. [D-Modem](https://github.com/D-Modem/D-Modem) uses it
for its SIP calls.

The fork adds support for more platforms and one SIP fix:

- AES, CTR and GCM on Mbed TLS, so that SRTP works without OpenSSL
- Windows 95 to Windows 11
- Mac OS X 10.0 to 10.6, and the classic Mac OS
- Haiku
- TCP for a SIP request that is larger than 1300 octets (RFC 3261, 18.1.1)

## Branches and tags

| Name | What it is |
| --- | --- |
| `main` | A copy of the upstream `main` branch, with no D-Modem changes. This file is the only addition. |
| `dmodem-4.13` | The D-Modem changes on libre v4.13.0 |
| `dmodem` | The D-Modem changes on libre v4.12.0 |
| `v4.13.0-dmodem.N` | The releases that D-Modem uses |

The D-Modem build gets the tag that `cmake/libre.cmake` in D-Modem names.
You do not have to build this repository yourself.

## Documentation

- [The libre README](../README.md): the upstream documentation, the build and the modules
- [D-Modem](https://github.com/D-Modem/D-Modem): the softmodem that uses this library

## Licence

libre is under the BSD 3-Clause licence ([LICENSE](../LICENSE)). The D-Modem
changes are under the same licence.
