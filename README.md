# Minishell Project

## Project Overview
This project is a custom command-line interpreter (shell) developed in C for Unix-like environments. It is designed to handle process management, inter-process communication, and I/O redirection with high reliability.

## Core Features Implemented
The following functionalities have been fully implemented and verified through automated testing:

* **Process Management**:
    * Execution of external commands using the fork-exec-wait model.
    * Proper handling of exit codes and child process termination.
* **Built-in Commands**:
    * 'cd': Supports absolute and relative path navigation with robust error reporting via perror.
    * 'exit' and 'quit': Gracefully terminates the shell environment.
* **I/O Redirection**:
    * Input redirection ('<').
    * Output redirection ('>' for truncate, '>>' for append).
    * Error redirection ('2>' and '2>>').
    * Combined output and error redirection ('&>').
* **Advanced Operators**:
    * Pipes ('|'): Anonymous pipes used to connect the stdout of one process to the stdin of another.
    * Parallel execution ('&'): Simultaneous execution of multiple commands.
    * Conditional Operators: Support for '&&' (execute if previous succeeded) and '||' (execute if previous failed) .
    * Sequential Execution: Commands separated by ';' are executed in strict order.
* **Environment Variables**:
    * Support for variable assignment (VAR=val).
    * Dynamic variable expansion (e.g., $VAR) within command arguments.

## Technical Implementation Details
* **Recursive Parsing**: The shell utilizes a tree-based execution model where 'parse_command' recursively processes nodes based on operator priority.
* **File Descriptor Management**: Strategic use of 'dup2', 'open', and 'close' ensures that redirections do not leak into the parent shell process.
* **Memory Safety**: Dynamic memory allocation for command arguments and word expansions is handled using 'malloc' and 'realloc' with appropriate error checking.
* **Error Handling**: Implements a 'DIE' macro for critical system failures and 'perror' for standard command errors.

## Project Structure
* src/: Contains the core implementation files: cmd.c, main.c, and utils.c.
* util/: Includes the command-line parser and support utilities.
* tests/: Contains the automated testing suite and grading scripts.

## Build and Usage
1. To compile the shell, navigate to the 'src' directory and run 'make'.
2. Launch the interpreter using './mini-shell'.
3. To run the validation suite, navigate to the 'tests' directory and execute 'make check'.

## Credits
* Implementation Logic: Constantin.
* Framework and Testing Infrastructure: Razvan Deaconescu and Gabriel Mocanu (UPB).
