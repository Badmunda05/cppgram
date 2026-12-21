// Regression fixture: type/function classification.
// Declarations before ---functions--- are types (constructors);
// declarations after ---functions--- are functions (RPCs with read_result).
//
// Expected: types::myObject with read_body; functions::getObject with read_result.

myObject#cafebabe id:long = MyObject;

---functions---

getObject#deadc0de id:long = MyObject;
