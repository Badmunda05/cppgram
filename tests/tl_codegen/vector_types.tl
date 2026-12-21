// Regression fixture: Vector<T> (boxed) and vector<T> (bare) fields.
// Expected: std::vector<std::shared_ptr<tl::Item>> for boxed, std::vector<...> for bare.

item#11111111 value:int = Item;
boxedList#22222222 items:Vector<Item> = BoxedList;
bareList#33333333 items:vector<Item> = BareList;
