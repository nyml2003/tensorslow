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
      node.reset_value();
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
    self.trainable = false;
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
        self.jacobi = Zeros((result.get_dimension(), self.get_dimension()));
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
  __init__(self, dim, init, trainable) {
    self.graph = graph;
    self.parents = [];
    self.children = [];
    self.value = null;
    self.jacobi = null;
    self.graph.add_node(self);
    self.dim = dim;
    self.trainable = trainable;
    if (init) {
      self.value = Normal(0.0, 0.001, self.dim);
    }
  }
  set_value(self, value) {
    self.reset_value();
    self.value = value;
  }
}
class TestNode extends Node {
  compute(self) {
  }
}
function test_add_node() {
  print("测试添加节点到图中");
  node = Variable([2, 2], false, false);
  print("节点是否被添加到graph.nodes:", node in graph.nodes);
  print("graph.nodes当前长度:", len(graph.nodes));
}
function test_clear_jacobi() {
  print("测试清除所有节点的雅可比矩阵");
  node = Variable([1, 1], false, false);
  node.jacobi = Ones([1, 1]);
  graph.clear_jacobi();
  print("清除后节点的jacobi是否为None:", node.jacobi === null);
}
function test_reset_value() {
  print("测试重置单个节点的值");
  node = Variable([1, 1], false, false);
  node.value = Ones([1, 1]);
  graph.reset_value();
  print("重置后节点的value是否为None:", node.value === null);
  node.value = Array([[1.0]]);
  graph.reset_value();
  print("重置后节点的value是否为None:", node.value === null);
}
function test_reset_value_with_children() {
  print("测试重置父节点时子节点也被重置");
  parent = Variable([1, 1], false, false);
  child = TestNode([Variable([1, 1], false, false)]);
  parent.value = Ones([1, 1]);
  child.value = Ones([1, 1]);
  graph.reset_value();
  print("父节点value是否为None", parent.value === null);
  print("子节点value是否为None", child.value === null);
}
graph.nodes = [];
test_add_node();
test_clear_jacobi();
test_reset_value();
test_reset_value_with_children();
