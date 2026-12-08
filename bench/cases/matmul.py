import numpy as np

n = 128
i = np.arange(n).reshape(n, 1)
j = np.arange(n).reshape(1, n)
a = ((i * 7 + j * 3) % 11 + 1).astype(np.float64)
b = a.copy()
c = a @ b
print(c[0, 0], c[n - 1, n - 1])
