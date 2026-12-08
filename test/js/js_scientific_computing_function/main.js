let a = Eye(3);
print(a);
let b = Array([
  [1.0, 2.0, 3.0],
  [4.0, 5.0, 6.0],
  [7.0, 8.0, 9.0]
]);
print(b);
let c = Zeros([3, 3]);
print(c);
let d = Ones([3, 3]);
print(d);
let e = Diag([1.0, 2.0, 3.0]);
print(b);
print(Transpose(b));
print(b.T);
let f = Array([
  [1.0, 2.0],
  [3.0, 4.0],
  [5.0, 6.0],
  [7.0, 8.0],
  [9.0, 10.0],
  [11.0, 12.0]
]);
print(Reshape(f, [3, 4]));
print(Reshape(f, [6, 2]));
print(f.shape);
print(Shape(f));
print(Concatenate([f, f]));
print(Ravel(f));
