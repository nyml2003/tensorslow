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
class LossFunction extends Node {
}
class CrossEntropyWithSoftMax extends LossFunction {
  compute(self) {
    prob = Softmax(self.parents[0].value);
    value = -Sum(self.parents[1].value * Log(prob));
    self.value = Array(value).reshape([1, 1]);
  }
  get_jacobi(self, parent) {
    prob = Softmax(self.parents[0].value);
    if (parent === self.parents[0]) {
      return (prob - self.parents[1].value).T;
    } else {
      return (-Log(prob)).T;
    }
  }
}
function test_cross_entropy_with_softmax() {
  logits = Array([[2.0, 1.0]]);
  labels = Array([[1.0, 0.0]]);
  logits_node = Variable([1, 2], false, false);
  labels_node = Variable([1, 1], false, false);
  logits_node.set_value(logits);
  labels_node.set_value(labels);
  loss_node = CrossEntropyWithSoftMax([logits_node, labels_node]);
  loss_node.forward();
  print("Computed loss:", loss_node.value);
  actual_jacobi_logits = loss_node.get_jacobi(logits_node);
  print("Actual Jacobian for logits:", actual_jacobi_logits);
  actual_jacobi_labels = loss_node.get_jacobi(labels_node);
  print("Actual Jacobian for labels:", actual_jacobi_labels);
}
test_cross_entropy_with_softmax();
