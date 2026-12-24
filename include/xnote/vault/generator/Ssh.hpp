/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Ssh.hpp

File Description:
##  SSH keys in the OpenSSH format
\**************************************************************/

#ifndef SSH_H
    #define SSH_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _nodiscard
    #include "xnote/crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <string_view>                   // std::string_view
    #include <string>                        // std::string

namespace xnote::vault::ssh { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

struct Key {
    std::string type; // ssh-ed25519, ssh-rsa, ecdsa-sha2-nistp256
    std::string publicLine; // "<type> <base64> <comment>"
    std::string fingerprint; // SHA256:<base64 without padding>
    xnote::crypto::SecureBuffer privateText; // OpenSSH private key (openssh-key-v1), always under a passphrase
};

//----------------------------------------------------------------//
/* FUNCTION */

// algorithm: ed25519, rsa3072, rsa4096, ecdsa-p256. The private part is encrypted with aes256-ctr, its key derived from
// the passphrase (8 bytes at least) by bcrypt_pbkdf. VaultInvalidGenerator, VaultCryptoFailure
_cold _nodiscard xnote::vault::ssh::Key generate(const std::string_view algorithm, const xnote::crypto::SecureBuffer& passphrase, const std::string_view comment, const unsigned rounds = 24);

} // namespace end
#endif /* SSH_H */
