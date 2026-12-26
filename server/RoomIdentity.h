#pragma once
#include <openssl/ssl.h>
#include <string>

namespace tee {
// Provision only new rooms. No credential is bundled or shared with other installs.
bool PrepareRoomIdentity(SSL_CTX *context,std::string &verifier,std::string &fingerprint);
}
