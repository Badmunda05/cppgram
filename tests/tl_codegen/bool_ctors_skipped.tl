// Regression fixture: Bool primitive constructors must be skipped.
// boolFalse and boolTrue are built-in scalars; generating an abstract Bool
// dispatch would shadow TlReader::read_bool().
//
// Expected: NO struct for boolFalse or boolTrue, NO abstract Bool variant in output.

boolFalse#bc799737 = Bool;
boolTrue#997275b5 = Bool;

// A constructor that uses Bool as a field type (must still compile).
toggle#11223344 value:Bool = Toggle;
