
# Ollo Programming Language

![Ollo language icon: ollan the happy square](ollan_hd.png)

> [!WARNING]
> This project is mid-development and unfinished

Ollo is: a C-like, interpreted programming language with static typing backed-in

Every program must declare a no-argument `main` function without a return
value. Top-level variable declarations create globals, initialized before
execution starts in `main`:

```ollo
greeting: str = "Hello, Ollo!"

fn main() {
    print(greeting)
}
```

## Quickstart

```ollo
git clone https://github.com/CantDoAsm/Ollo-lang
cd Ollo/build
make release
./ollo main.olo
```

## Prerequisites

Ollo is an entirely `C99` standard codebase. Although testing uses POSIX `clock_gettime` function. You can build the project using the Makefile in the build directory.

```Bourne shell
cd build
make release -j<num_cores>
```

## Overview

### Variables

Variables declared inside a block are visible only in that block and its
nested blocks. An inner declaration may shadow an outer variable:

```ollo
x: int = 1

fn main() {
    {
        x: int = 2
        print(x, "\n")
    }
    print(x)
}
```

This prints `2` and then `1`.

Variables can be updated with `=` after they have been declared. The assigned
value must have the variable's declared type:

```ollo
count: int = 1

fn main() {
    count = count + 1
    print(count)
}
```

This prints `2`.

### conditionals

`If` statements execute a block based on a boolean condition

```ollo
is_raining: boolean = true

fn main() {
    if is_raining {
        print("Bring an umbrella!")
    } else {
        print("No need for an umbrella")
    }
}
```

this prints "Bring an umbrella!"

### loops

`while` loops execute a block while a condition is true

```ollo
n: int = 5

fn main() {
    while n > 0 {
        print(n, "\n")
        n = n - 1
    }
}
```

this prints
5
4
3
2
1

### functions

the `fn` keyword is used to declare a function, followed by its name, a parameter list and the function block. With an optional return value by adding '-> \<type>' after the parameter list

```ollo
fn greet(name: str) {
    print("hello, ", name, "!\n")
}

fn add(x:int, y: int) -> int{
    return a + b
}

fn main() {
    greet("ollan") ; the icon's name
    print("did you know that 1 + 1 = ", add(1, 1), "?\n")
}

```

this prints
hello, ollan!
did you know that 1 + 1 = 2?

### structs 

structs are a sort of 'blueprint' to make a user-defined data-structure that group related data together. They can hold primitive types or other structs as well.

```ollo
struct Person {
	name: str,
	age: int
}

struct Student {
  personal_info: Person,
  class: str,
  grade: int
}

fn main() {
  bar: Student = {personal_info = {name = "marcus", age = 18}, class = "fifth", grade = 64}
  print("our best student's information:\n")
  print("name: ", bar.personal_info.name, "\n")
  print("age: ", bar.personal_info.age, "\n")
  print("class: ", bar.class,   "\n")
  print("grade: ", bar.grade,   "\n")

}
```

