# Microsoft Developer Studio Project File - Name="BearSSL" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# TARGTYPE "Win32 (x86) Static Library" 0x0104

CFG=BearSSL - Win32 Release
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "BearSSL.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "BearSSL.mak" CFG="BearSSL - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "BearSSL - Win32 Release" (based on "Win32 (x86) Static Library")
!MESSAGE "BearSSL - Win32 Debug" (based on "Win32 (x86) Static Library")
!MESSAGE 

# Begin Project
# PROP AllowPerConfigDependencies 0
# PROP Scc_ProjName ""
# PROP Scc_LocalPath ""
CPP=cl.exe
RSC=rc.exe

!IF  "$(CFG)" == "BearSSL - Win32 Release"

# PROP BASE Use_MFC 0
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release\BearSSL"
# PROP BASE Intermediate_Dir "Release\BearSSL"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release\BearSSL"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /W3 /GX /O2 /D "WIN32" /D "NDEBUG" /D "_MBCS" /D "_LIB" /YX /FD /c
# ADD CPP /nologo /MT /W3 /GX /O2 /I ".\include\vc6_shim" /I ".\third_party\bearssl-0.6\inc" /I ".\third_party\bearssl-0.6\src" /D "WIN32" /D "_WIN32_WINNT=0x0500" /D "WINVER=0x0500" /D "NDEBUG" /D "_MBCS" /D "_LIB" /FD /c
# SUBTRACT CPP /YX
# ADD BASE RSC /l 0x804 /d "NDEBUG"
# ADD RSC /l 0x804 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LIB32=link.exe -lib
# ADD BASE LIB32 /nologo
# ADD LIB32 /nologo /out:"Release\BearSSL.lib"

!ELSEIF  "$(CFG)" == "BearSSL - Win32 Debug"

# PROP BASE Use_MFC 0
# PROP BASE Use_Debug_Libraries 1
# PROP BASE Output_Dir "Debug\BearSSL"
# PROP BASE Intermediate_Dir "Debug\BearSSL"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "Debug"
# PROP Intermediate_Dir "Debug\BearSSL"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /W3 /Gm /GX /ZI /Od /D "WIN32" /D "_DEBUG" /D "_MBCS" /D "_LIB" /YX /FD /GZ /c
# ADD CPP /nologo /MTd /W3 /Gm /GX /ZI /Od /I ".\include\vc6_shim" /I ".\third_party\bearssl-0.6\inc" /I ".\third_party\bearssl-0.6\src" /D "WIN32" /D "_WIN32_WINNT=0x0500" /D "WINVER=0x0500" /D "_DEBUG" /D "_MBCS" /D "_LIB" /FD /GZ /c
# SUBTRACT CPP /YX
# ADD BASE RSC /l 0x804 /d "_DEBUG"
# ADD RSC /l 0x804 /d "_DEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LIB32=link.exe -lib
# ADD BASE LIB32 /nologo
# ADD LIB32 /nologo /out:"Debug\BearSSL.lib"

!ENDIF 

# Begin Target

# Name "BearSSL - Win32 Release"
# Name "BearSSL - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\aead\ccm.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\aead\eax.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\aead\gcm.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\ccopy.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\dec16be.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\dec16le.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\dec32be.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\dec32le.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\dec64be.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\dec64le.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\enc16be.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\enc16le.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\enc32be.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\enc32le.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\enc64be.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\enc64le.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\pemdec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\codec\pemenc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_all_m15.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_all_m31.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_c25519_i15.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_c25519_i31.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_c25519_m15.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_c25519_m31.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_curve25519.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_default.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_keygen.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_p256_m15.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_p256_m31.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_prime_i15.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_prime_i31.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_pubkey.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_secp256r1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_secp384r1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ec_secp521r1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_atr.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_default_sign_asn1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_default_sign_raw.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_default_vrfy_asn1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_default_vrfy_raw.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i15_bits.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i15_sign_asn1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i15_sign_raw.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i15_vrfy_asn1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i15_vrfy_raw.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i31_bits.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i31_sign_asn1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i31_sign_raw.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i31_vrfy_asn1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_i31_vrfy_raw.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ec\ecdsa_rta.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\dig_oid.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\dig_size.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\ghash_ctmul.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\ghash_ctmul32.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\ghash_ctmul64.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\ghash_pclmul.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\ghash_pwr8.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\md5.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\md5sha1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\mgf1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\multihash.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\sha1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\sha2big.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\hash\sha2small.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_add.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_bitlen.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_decmod.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_decode.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_decred.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_encode.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_fmont.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_iszero.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_moddiv.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_modpow.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_modpow2.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_montmul.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_mulacc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_muladd.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_ninv15.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_reduce.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_rshift.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_sub.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i15_tmont.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_add.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_bitlen.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_decmod.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_decode.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_decred.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_encode.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_fmont.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_iszero.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_moddiv.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_modpow.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_modpow2.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_montmul.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_mulacc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_muladd.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_ninv31.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_reduce.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_rshift.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_sub.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i31_tmont.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_add.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_bitlen.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_decmod.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_decode.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_decred.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_div32.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_encode.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_fmont.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_iszero.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_modpow.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_montmul.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_mulacc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_muladd.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_ninv32.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_reduce.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_sub.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i32_tmont.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\int\i62_modpow2.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\kdf\hkdf.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\mac\hmac.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\mac\hmac_ct.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rand\aesctr_drbg.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rand\hmac_drbg.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rand\sysrng.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_keygen.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_modulus.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_oaep_decrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_oaep_encrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_pkcs1_sign.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_pkcs1_vrfy.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_priv.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_privexp.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_pub.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_default_pubexp.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_keygen.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_modulus.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_oaep_decrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_oaep_encrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_pkcs1_sign.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_pkcs1_vrfy.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_priv.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_privexp.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_pub.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i15_pubexp.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_keygen.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_keygen_inner.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_modulus.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_oaep_decrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_oaep_encrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_pkcs1_sign.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_pkcs1_vrfy.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_priv.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_privexp.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_pub.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i31_pubexp.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i32_oaep_decrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i32_oaep_encrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i32_pkcs1_sign.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i32_pkcs1_vrfy.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i32_priv.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i32_pub.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i62_keygen.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i62_oaep_decrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i62_oaep_encrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i62_pkcs1_sign.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i62_pkcs1_vrfy.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i62_priv.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_i62_pub.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_oaep_pad.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_oaep_unpad.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_pkcs1_sig_pad.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_pkcs1_sig_unpad.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\rsa\rsa_ssl_decrypt.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\settings.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\prf.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\prf_md5sha1.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\prf_sha256.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\prf_sha384.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_ccert_single_ec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_ccert_single_rsa.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_client.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_client_default_rsapub.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_client_full.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_engine.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_engine_default_aescbc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_engine_default_aesccm.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_engine_default_aesgcm.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_engine_default_chapol.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_engine_default_descbc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_engine_default_ec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_engine_default_ecdsa.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_engine_default_rsavrfy.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_hashes.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_hs_client.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_hs_server.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_io.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_keyexport.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_lru.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_rec_cbc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_rec_ccm.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_rec_chapol.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_rec_gcm.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_scert_single_ec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_scert_single_rsa.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server_full_ec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server_full_rsa.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server_mine2c.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server_mine2g.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server_minf2c.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server_minf2g.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server_minr2g.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server_minu2g.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\ssl\ssl_server_minv2g.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_big_cbcdec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_big_cbcenc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_big_ctr.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_big_ctrcbc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_big_dec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_big_enc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_common.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct_cbcdec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct_cbcenc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct_ctr.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct_ctrcbc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct_dec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct_enc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct64.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct64_cbcdec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct64_cbcenc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct64_ctr.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct64_ctrcbc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct64_dec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_ct64_enc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_pwr8.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_pwr8_cbcdec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_pwr8_cbcenc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_pwr8_ctr.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_pwr8_ctrcbc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_small_cbcdec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_small_cbcenc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_small_ctr.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_small_ctrcbc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_small_dec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_small_enc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_x86ni.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_x86ni_cbcdec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_x86ni_cbcenc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_x86ni_ctr.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\aes_x86ni_ctrcbc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\chacha20_ct.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\chacha20_sse2.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\des_ct.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\des_ct_cbcdec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\des_ct_cbcenc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\des_support.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\des_tab.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\des_tab_cbcdec.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\des_tab_cbcenc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\poly1305_ctmul.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\poly1305_ctmul32.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\poly1305_ctmulq.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\symcipher\poly1305_i15.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\asn1enc.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\encode_ec_pk8der.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\encode_ec_rawder.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\encode_rsa_pk8der.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\encode_rsa_rawder.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\skey_decoder.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\x509_decoder.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\x509_knownkey.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\x509_minimal.c
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\x509\x509_minimal_full.c
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\inc\bearssl.h
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\config.h
# End Source File
# Begin Source File

SOURCE=.\\third_party\bearssl-0.6\src\inner.h
# End Source File
# Begin Source File

SOURCE=.\\include\vc6_shim\stdint.h
# End Source File
# End Group
# End Target
# End Project
