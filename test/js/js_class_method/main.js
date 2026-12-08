class Animal {
  speak(self) { print('Animal speaks'); }
}
class Dog extends Animal {
  speak(self) { print('Dog barks'); }
}
Animal().speak();
Dog().speak();
