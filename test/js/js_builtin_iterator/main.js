for (const x of [1, 2, 3, 4]) {
  print(x);
}

class MyNumbers {
  __iter__(self) { self.a = 1; return self; }
  __next__(self) {
    let x = self.a;
    self.a += 1;
    return x;
  }
}

let myclass = MyNumbers();
let myiter = iter(myclass);
print(next(myiter));
print(next(myiter));
print(next(myiter));
print(next(myiter));
print(next(myiter));

function countdown(n) {
  while (n > 0) {
    yield n;
    n -= 1;
  }
}

let generator = countdown(5);
print(next(generator));
print(next(generator));
print(next(generator));

for (const value of generator) {
  print(value);
}

let arr = [1, 2, 3, 4, 5];
for (let i = 0; i < len(arr); i += 1) {
  print(arr[i]);
}
