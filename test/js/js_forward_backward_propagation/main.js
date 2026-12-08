class Graph {
  __init__(self) {
    self.nodes = [];
  }
  add_node(self, node) {
    self.nodes.append(node);
  }
  clear_jacobi(self) {
    for (const node of self.nodes) {
      node.clear_jacobi();
    }
  }
  reset_value(self) {
    for (const node of self.nodes) {
      node.reset_value(false);
    }
  }
}
graph = Graph();
class Node {
  __init__(self, parents) {
    self.graph = graph;
    self.parents = parents;
    self.children = [];
    self.value = null;
    self.jacobi = null;
    for (const parent of self.parents) {
      parent.children.append(self);
    }
    self.graph.add_node(self);
  }
  get_parents(self) {
    return self.parents;
  }
  get_children(self) {
    return self.children;
  }
  forward(self) {
    for (const node of self.parents) {
      if (node.value === null) {
        node.forward();
      }
    }
    self.compute();
  }
  compute(self) {
  }
  backward(self, result) {
    if (self.jacobi === null) {
      if (self === result) {
        self.jacobi = Eye(self.get_dimension());
      } else {
        self.jacobi = Zeros([result.get_dimension(), self.get_dimension()]);
        for (const child of self.get_children()) {
          if (child.value !== null) {
            self.jacobi += child.backward(result) @ child.get_jacobi(self);
          }
        }
      }
    }
    return self.jacobi;
  }
  clear_jacobi(self) {
    self.jacobi = null;
  }
  reset_value(self) {
    self.value = null;
    for (const child of self.children) {
      child.reset_value();
    }
  }
  get_shape(self) {
    return self.value.shape;
  }
  get_dimension(self) {
    return self.value.shape[0] * self.value.shape[1];
  }
}
class Variable extends Node {
  __init__(self, dim, init) {
    self.graph = graph;
    self.parents = [];
    self.children = [];
    self.value = null;
    self.jacobi = null;
    self.graph.add_node(self);
    self.dim = dim;
    if (init) {
      self.value = Normal(0.0, 0.001, self.dim);
    }
  }
  set_value(self, value) {
    self.reset_value();
    self.value = value;
  }
}
class Operator extends Node {
}
class Add extends Operator {
  compute(self) {
    self.value = Zeros(self.parents[0].get_shape());
    for (const parent of self.parents) {
      self.value += parent.value;
    }
  }
  get_jacobi(self, parent) {
    return Eye(self.get_dimension());
  }
}
class MatrixMultiply extends Operator {
  compute(self) {
    self.value = self.parents[0].value @ self.parents[1].value;
  }
  get_jacobi(self, parent) {
    parent0 = self.parents[0];
    parent1 = self.parents[1];
    lhs_shape = parent0.get_shape();
    m = lhs_shape[0];
    n = lhs_shape[1];
    k = parent1.get_shape()[1];
    if (parent === parent0) {
      t = parent1.value.T;
      jacobi = Zeros([m * k, m * n]);
      for (let i = 0; i < m; i += 1) {
        jacobi[i * k:(i + 1) * k, i * n:(i + 1) * n] = t;
      }
      return jacobi;
    }
    if (parent === parent1) {
      jacobi = Zeros([m * k, n * k]);
      for (let i = 0; i < m; i += 1) {
        for (let j = 0; j < n; j += 1) {
          jacobi[i * k:(i + 1) * k, j * k:(j + 1) * k] = Eye(k) * parent0.value[i, j];
        }
      }
      return jacobi;
    }
  }
}
A = Variable([2, 3], false);
B = Variable([3, 2], false);
C = Variable([2, 2], false);
matmul = MatrixMultiply([A, B]);
add = Add([matmul, C]);
A.set_value(Array([[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]));
B.set_value(Array([[7.0, 8.0], [9.0, 10.0], [11.0, 12.0]]));
C.set_value(Array([[1.0, 2.0], [3.0, 4.0]]));
add.forward();
print("Forward result (Z):");
print(add.value);
A.backward(add);
B.backward(add);
C.backward(add);
print("Gradients:");
print("Gradient of Z w.r.t A:");
print(A.jacobi);
print("Gradient of Z w.r.t B:");
print(B.jacobi);
print("Gradient of Z w.r.t C:");
print(C.jacobi);
