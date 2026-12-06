// MD5 by the test suite of RFC 1321, and across the block boundaries.
#include "TestHarness.hpp"
#include "formats/Md5.hpp"
#include <string>

using calcu::formats::md5Hex;

namespace {
std::string md5(const std::string& s) { return md5Hex(reinterpret_cast<const std::uint8_t*>(s.data()), s.size()); }
} // namespace

TEST(md5_rfc1321_suite) {
    CHECK_EQ(md5(""), std::string("d41d8cd98f00b204e9800998ecf8427e"));
    CHECK_EQ(md5("a"), std::string("0cc175b9c0f1b6a831c399e269772661"));
    CHECK_EQ(md5("abc"), std::string("900150983cd24fb0d6963f7d28e17f72"));
    CHECK_EQ(md5("message digest"), std::string("f96b697d7cb7938d525a2f31aaf161d0"));
    CHECK_EQ(md5("abcdefghijklmnopqrstuvwxyz"), std::string("c3fcd3d76192e4007dfb496cca67e13b"));
    CHECK_EQ(md5("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"),
             std::string("d174ab98d277d9f5a5611c2c9f419d9f"));
    CHECK_EQ(md5("12345678901234567890123456789012345678901234567890123456789012345678901234567890"),
             std::string("57edf4a22be3c955ac49da2e2107b67a"));
}

// 55 and 56 bytes: the length still fits the last block, or needs one more.
TEST(md5_tail_lengths) {
    CHECK_EQ(md5(std::string(55, 'a')), std::string("ef1772b6dff9a122358552954ad0df65"));
    CHECK_EQ(md5(std::string(56, 'a')), std::string("3b0c8ac703f828b04c6c197006d17218"));
    CHECK_EQ(md5(std::string(64, 'a')), std::string("014842d480b571495a4a0363793f7367"));
}
