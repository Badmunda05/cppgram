// Regression fixture: flags + flags2 combined, Bool fields, optional string.
// Expected: struct richMsg with both flags_ and flags2_ words, optional fields, bool fields.

richMsg#aabbccdd flags:# flags2:# text:string bold:flags.0?true italic:flags.1?true preview:flags.2?Bool link:flags2.0?string = RichMsg;
