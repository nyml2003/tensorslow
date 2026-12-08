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
class Step extends Operator {
  compute(self) {
    parent0 = self.parents[0];
    shape = parent0.get_shape();
    self.value = Zeros(shape);
    for (let i = 0; i < shape[0]; i += 1) {
      for (let j = 0; j < shape[1]; j += 1) {
        if (parent0.value[i, j] >= 0.0) {
          self.value[i, j] = 1.0;
        }
      }
    }
  }
  get_jacobi(self, parent) {
    return Zeros(self.parents[0].get_shape());
  }
}
class LossFunction extends Node {
}
class PerceptionLoss extends LossFunction {
  compute(self) {
    parent0 = self.parents[0];
    shape = parent0.get_shape();
    row = shape[0];
    col = shape[1];
    self.value = Zeros(shape);
    for (let i = 0; i < row; i += 1) {
      for (let j = 0; j < col; j += 1) {
        if (parent0.value[i, j] >= 0.0) {
          self.value[i, j] = 0.0;
        } else {
          self.value[i, j] = -parent0.value[i, j];
        }
      }
    }
  }
  get_jacobi(self, parent) {
    parent0 = self.parents[0];
    shape = parent0.get_shape();
    row = shape[0];
    col = shape[1];
    diag = Zeros([row, col]);
    for (let i = 0; i < row; i += 1) {
      for (let j = 0; j < col; j += 1) {
        if (parent0.value[i, j] < 0.0) {
          diag[i, j] = -1.0;
        }
      }
    }
    return Diag(diag.ravel());
  }
}
x = Variable([3, 1], true);
y = Variable([3, 1], true);
z = Add([x, y]);
x.set_value(Array([[1.0], [-2.0], [0.0]]));
step_node = Step([x]);
loss_node = PerceptionLoss([step_node]);
loss_node.forward();
print("组合 Step 和 PerceptionLoss 的正向传播结果 (损失值):");
print(loss_node.value);
jacobi = loss_node.backward(loss_node);
print("组合 Step 和 PerceptionLoss 的反向传播结果 (雅可比矩阵):");
print(jacobi);
