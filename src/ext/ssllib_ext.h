// PumpkinOS additions to the Palm OS SslLib.
#ifndef SSLLIB_EXT_H
#define SSLLIB_EXT_H

// SslContextSetPtr(refnum, ctx, sslAttrPumpkinHostName, name): the server name,
// for SNI and the certificate check. Palm OS had no attribute for it.
#define sslAttrPumpkinHostName 0x50480001

#endif
