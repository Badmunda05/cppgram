// Regression fixture: bytes vs string are distinct built-in types.
// bytes maps to Bytes (raw byte buffer), string maps to std::string.
// Expected: Bytes auth_key; std::string username;

authData#aabbccee auth_key:bytes username:string = AuthData;
