
# Ollo Programming Language

![Ollo language icon: ollan the happy square](ollan_hd.png)

> [!WARNING]
> This project is mid-development and unfinished

Ollo is: a C-like, interpreted programming language with static typing backed-in

## Blocks and variables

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

## Prerequisites

Ollo is an entirely c99 standard codebase meaning you only need a c compiler
to compile all source files into one, for example:

```Bourne shell
cd src
gcc *.c -o ollo
./ollo <file>
```
