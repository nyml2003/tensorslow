class Base {
  say(self) { print('Calling Base class method say()'); }
}
class Derived extends Base {
  say(self) { print('Calling Derived class method say()'); }
}
let d = Derived();
d.say();
