#pragma once
#include "../core/base.h"

namespace aoc::crypt {
string md5(string_view s);
string sha256(string_view s);
string sha512(string_view s, bool only384 = false);
string rc4(string_view key, string_view data);
string aesDecrypt(string_view key, string_view iv, string_view data, bool unpad);
string aesEncrypt(string_view key, string_view iv, string_view data);
}
