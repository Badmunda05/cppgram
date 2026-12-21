// Regression fixture: a declaration with an explicit id — verify it is accepted.
// The generator requires explicit #id on every declaration it processes.
//
// Expected: struct explicitWidget with kId = 0xcafe1234.

explicitWidget#cafe1234 name:string count:int = ExplicitWidget;
