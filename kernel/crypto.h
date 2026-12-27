// Cryptography used by TLS: hashes, ciphers, signatures, certificates.
#pragma once
#include "kernel.h"
typedef struct{u32 h[8];u8 b[64];u64 n;}Sha; void sinit(Sha*); void supd(Sha*,const void*,u64); void sfin(const Sha*,u8*);
void hash(int bits,const u8*d,u64 n,u8*o);                             // SHA-256 / 384 / 512
typedef struct{int aes;u8 k[32];u32 rk[44];u64 hl[16],hh[16];}Key;     // aes: AES-128-GCM, otherwise ChaCha20-Poly1305
void key_set(Key*,int aes,const u8*k); void seal(Key*,const u8*nonce,const u8*ad,u32 an,u8*d,u32 n,u8*tag); int unseal(Key*,const u8*nonce,const u8*ad,u32 an,u8*d,u32 n,const u8*tag);
void x25519(u8*q,const u8*n,const u8*p); int p256_mul(const u8*k,const u8*pt,u8*out); // pt/out: 64 bytes x,y; pt = NULL is the generator
int sig_ok(int alg,const u8*spki,u32 kn,const u8*msg,u64 mn,const u8*sig,u32 sn);     // alg: TLS signature scheme number
typedef struct{const u8*d;u32 n;const u8*tbs;u32 tn;const u8*iss;u32 in;const u8*sub;u32 un;const u8*key;u32 kn;const u8*san;u32 san_n;const u8*sig;u32 sn;int alg,ca;i64 from,to;}Cert;
int cert_parse(Cert*,const u8*d,u32 n); const char*chain_check(Cert*c,int n,const char*host,i64 now); // NULL when trusted
extern const u8 roots_bin[];
