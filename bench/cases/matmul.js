function buildMatrix(n) {
  let rows = [];
  for (let i = 0; i < n; i += 1) {
    let row = [];
    for (let j = 0; j < n; j += 1) {
      row.append(float((i * 7 + j * 3) % 11 + 1));
    }
    rows.append(row);
  }
  return rows;
}
let n = 128;
let a = Array(buildMatrix(n));
let b = Array(buildMatrix(n));
let c = a @ b;
print(c[0, 0], c[n - 1, n - 1]);
