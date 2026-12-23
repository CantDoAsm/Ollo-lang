
# Ollo Programming Language

![Ollo language icon: ollan the happy square](ollan_hd.png)

> [!WARNING]
> This project is mid-development and unfinished

Ollo is: a C-like, interpreted programming language with static typing backed-in

## Quickstart

```ollo
git clone https://github.com/CantDoAsm/Ollo
cd Ollo/build
make release
./ollo source.olo
```

## Overview

Variables declared inside a block are visible only in that block and its
nested blocks. An inner declaration may shadow an outer variable:

```ollo
x: int = 1
{
    x: int = 2
    print(x)
}
print(x)
```

This prints `2` and then `1`.

Variables can be updated with `=` after they have been declared. The assigned
value must have the variable's declared type:

```ollo
count: int = 1
count = count + 1
print(count)
```

This prints `2`.

`If` statements execute a block based on a boolean condition

```ollo
is_raining: boolean = true
if is_raining {
    print("Bring an umbrella!")
} else {
    print("No need for an umbrella")
}
```

this prints "Bring an umbrella!"

`while` loops execute a block while a condition is true

```ollo
n: int = 5
while n > 0 {
    print(n)
    n = n - 1
}
```

this prints
5
4
3
2
1

## Prerequisites

Ollo is an entirely `C99` standard codebase. Although testing uses POSIX `clock_gettime` function. You can build the project using the Makefile in the build directory.

```Bourne shell
cd build
make -j<num_cores>
./ollo source.olo
```
