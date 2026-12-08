class Animal {
  speak(self) { print('Animal speaks'); }
}
class Dog extends Animal {
  speak(self) { print('Dog barks'); }
}
class Cat extends Animal {
  speak(self) { print('Cat meows'); }
}
Animal().speak();
Dog().speak();
Cat().speak();
