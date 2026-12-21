# bcrypt.dll: Cryptography API: Next Generation. Random numbers so far; hashes and ciphers come with M4's Tier 3.
dll bcrypt.dll 0x182800000

module bcrypt bcrypt
BCryptGenRandom status(handle,ptr,u32,u32) implemented
