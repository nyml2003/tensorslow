class A {
  __str__(self) { return "A"; }
}

let lst = [true, false, 1, 0, 0.1, 0.0, null, '', 'abc', [], [1, 2, 3], A()];

for (const i of lst) {
  print("i =", i);
  print("bool(i) =", bool(i));
  print("not i =", !i);
}

for (const i of [true, false]) {
  for (const j of [true, false]) {
    print("i =", i, "j =", j);
    print("i and j =", i && j);
    print("i or j =", i || j);
    print("i is j =", i === j);
    print("i is not j =", i !== j);
  }
}
