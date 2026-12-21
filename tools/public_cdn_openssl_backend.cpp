// SPDX-License-Identifier: MIT
// Test-only primitive adapter. Never linked into the production engine.
#include "crypto_backend.h"
#include <openssl/evp.h>
#include <climits>
namespace cppgram::mtproto::backend {
Bytes sha256(const Bytes& input) {
    Bytes out(32); unsigned n=0;
    if(EVP_Digest(input.data(),input.size(),out.data(),&n,EVP_sha256(),nullptr)!=1 || n!=32)
        throw CryptoError("test SHA256 failure");
    return out;
}
struct Aes256Ctr::Impl {
    EVP_CIPHER_CTX* ctx=EVP_CIPHER_CTX_new();
    ~Impl() {EVP_CIPHER_CTX_free(ctx);}
};
Aes256Ctr::Aes256Ctr(const Bytes& key,const Bytes& iv) : impl_(std::make_unique<Impl>()) {
    if(!impl_->ctx || key.size()!=32 || iv.size()!=16 ||
       EVP_EncryptInit_ex(impl_->ctx,EVP_aes_256_ctr(),nullptr,key.data(),iv.data())!=1)
        throw CryptoError("test AES init failure");
}
Aes256Ctr::~Aes256Ctr()=default;
void Aes256Ctr::crypt(const std::uint8_t* in,std::uint8_t* out,std::size_t size) {
    int n=0;
    if(size>INT_MAX || EVP_EncryptUpdate(impl_->ctx,out,&n,in,static_cast<int>(size))!=1 ||
       n!=static_cast<int>(size)) throw CryptoError("test AES failure");
}
}
