// SPDX-License-Identifier: BSD-3-Clause

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cmd.h"
#include "utils.h"

#define READ		0
#define WRITE		1

/**
 * Internal change-directory command.
 */
static bool shell_cd(char *directory)
{
	/* TODO: Execute cd. */
    //char *directory = get_word(dir);

    // if command cd , go HOME
    if (directory == NULL) {
        const char *home = getenv("HOME");
        if (home == NULL) return 1;
        if (chdir(home) != 0) {
            return 1;
        }
        return 0;
    }


    if (chdir(directory) != 0) {
        printf("no such file or directory\n");
        return 1;
    }
	return 0;
}

/**
 * Internal exit/quit command.
 */
static int shell_exit(void)
{
	/* Execute exit/quit. */

	return SHELL_EXIT; /* Replace with actual exit code. */
}

static int executing_builtin(simple_command_t *s, char *command, char **argv, int argc)
{
    // getting file descriptors to restore them
    int initial_out = dup(STDOUT_FILENO);
    int initial_err = dup(STDERR_FILENO);

    char *out = NULL;
    char *err = NULL;
    if (s->out != NULL) {
        out = get_word(s->out);
        int flags = O_WRONLY | O_CREAT;

        // checking if it has append
        if (s->io_flags & IO_OUT_APPEND) {
            flags |= O_APPEND;
        } else {
            flags |= O_TRUNC;
        }

        int out_file = open(out, flags, 0644);
        
        dup2(out_file, STDOUT_FILENO);
        close(out_file);
    }

    if (s->err != NULL) {
        err = get_word(s->err);

        //checking for &>
        if (out != NULL && strcmp(out, err) == 0) {
            dup2(STDOUT_FILENO, STDERR_FILENO);
        } else {
            int flags = O_WRONLY | O_CREAT;

            if (s->io_flags & IO_ERR_APPEND) {
                flags |= O_APPEND;
            } else {
                flags |= O_TRUNC;
            }

            int err_file = open(err, flags, 0644);
        
            dup2(err_file, STDERR_FILENO);
            close(err_file);
        }
    }

    int ret_status = 0;

    // if cd was called
    if (strcmp(command, "cd") == 0) {
        // executing internal cd
        if (argc > 1) {
            ret_status = shell_cd(argv[argc - 1]);
        } else {
            ret_status = shell_cd(NULL);
        }
    }

    // if quit/exit was called
    if ((strcmp(command, "quit") == 0)
        || (strcmp(command, "exit") == 0)) {
        // exiting the shell
        ret_status = shell_exit();
    }

    // freeing whats left and restoring fd
    dup2(initial_out, STDOUT_FILENO);
    dup2(initial_err, STDERR_FILENO);
    close(initial_err);
    close(initial_out);
    
    if (out != NULL)
        free(out);
    if (err != NULL)
        free(err);

    return ret_status;
}

int child_executing(simple_command_t *s, char **argv, int argc)
{
    if (s->in != NULL) {
        char *in = get_word(s->in);
        int flags = O_RDONLY;
        int in_file = open(in, flags);

        dup2(in_file, STDIN_FILENO);
        close(in_file);
        free(in);
    }

    char *out;
    if (s->out != NULL) {
        out = get_word(s->out);
        int flags = O_WRONLY | O_CREAT;

        // checking if it has append
        if (s->io_flags & IO_OUT_APPEND) {
            flags |= O_APPEND;
        } else {
            flags |= O_TRUNC;
        }

        int out_file = open(out, flags, 0644);
        
        dup2(out_file, STDOUT_FILENO);
        close(out_file);
    }

    if (s->err != NULL) {
        char *err = get_word(s->err);

        //checking for &>
        if (out != NULL && strcmp(out, err) == 0) {
            dup2(STDOUT_FILENO, STDERR_FILENO);
        } else {
            int flags = O_WRONLY | O_CREAT;

            if (s->io_flags & IO_ERR_APPEND) {
                flags |= O_APPEND;
            } else {
                flags |= O_TRUNC;
            }

            int err_file = open(err, flags, 0644);
        
            dup2(err_file, STDERR_FILENO);
            close(err_file);
        }
        free(err);
    }

    if (out != NULL)
        free(out);

    execvp(argv[0], argv);
    printf("Execution failed for '%s'\n", argv[0]);
    // if execvp didnt work
    exit(1);
}

/**
 * Parse a simple command (internal, environment variable assignment,
 * external command).
 */
static int parse_simple(simple_command_t *s, int level, command_t *father)
{
	/* Sanity checks. */
    if (s == NULL || s->verb == NULL) {
        return -1;
    }
    
    // ret_code
    int ret = 0;

    // getting command as string
    char *command = get_word(s->verb);

    // getting argc and argv
    int c_argc;
    char **c_argv = NULL;
    c_argv = get_argv(s, &c_argc);

	/* If builtin command, execute the command. */
    if (strcmp(command, "cd") == 0
        || strcmp(command, "exit") == 0
        || strcmp(command, "quit") == 0) {
        ret = executing_builtin(s, command, c_argv, c_argc);

        free(c_argv);
        free(command);

        return ret;
    }

	/* If variable assignment, execute the assignment and return
	 * the exit status.
	 */
    if (s->verb->next_part != NULL
        && strcmp(s->verb->next_part->string, "=") == 0) {

        const char *var_env = s->verb->string;
        
        // value is everything after the equal sign
        char *value = get_word(s->verb->next_part->next_part);
        
        // set it to empty string "" if val is null
        if (value != NULL) {
            setenv(var_env, value, 1);
        } else {
            setenv(var_env, "", 1);
        }
        
        if (value != NULL) free(value);

        return 0;
    }

	/*: If external command:
	 *   1. Fork new process
	 *     2c. Perform redirections in child
	 *     3c. Load executable in child
	 *   2. Wait for child
	 *   3. Return exit status
	 */
    pid_t f_return = fork();
    if (f_return == 0) {
        // execute commands as the child
        ret = child_executing(s, c_argv, c_argc);
    } else if (f_return > 0) {
        // waiting for the child
        int status;
        waitpid(f_return, &status, 0);

        if (WIFEXITED(status)) {
            return WEXITSTATUS(status);
        }
        return status;
    }

    free(c_argv);
    free(command);
	return 1; /*: Replace with actual exit status. */
}

/**
 * Process two commands in parallel, by creating two children.
 */
static bool run_in_parallel(command_t *cmd1, command_t *cmd2, int level,
		command_t *father)
{
	/* : Execute cmd1 and cmd2 simultaneously. */
    pid_t left_child = fork();

    if (left_child == 0) {
        int ret = parse_command(cmd1, level + 1, father);
        exit(ret);
    }

    pid_t right_child = fork();

    if (right_child == 0) {
        int ret = parse_command(cmd2, level + 1, father);
        exit(ret);
    }

    int status1, status2;
    waitpid(left_child, &status1, 0);
    waitpid(right_child, &status2, 0);

    // we only care about what exit code has the secod
    if (WIFEXITED(status2)) {
        return WEXITSTATUS(status2);
    }
    return status2; /*: Replace with actual exit status. */
}

/**
 * Run commands by creating an anonymous pipe (cmd1 | cmd2).
 */
static int run_on_pipe(command_t *cmd1, command_t *cmd2, int level,
		command_t *father)
{
	/* Redirect the output of cmd1 to the input of cmd2. */
    int pipefd[2];

    if (pipe(pipefd) < 0) {
        return false;
    }

    pid_t left_child = fork();

    if (left_child == 0) {
        // closing unused
        close(pipefd[0]);

        dup2(pipefd[1], STDOUT_FILENO);

        // closing og so only copy remains
        close(pipefd[1]);

        int ret = parse_command(cmd1, level + 1, father);
        exit(ret);
    }

    pid_t right_child = fork();

    if (right_child == 0) {
        // closing unused
        close(pipefd[1]);

        dup2(pipefd[0], STDIN_FILENO);

        // closing og so only copy remains
        close(pipefd[0]);

        int ret = parse_command(cmd2, level + 1, father);
        exit(ret);
    }

    // cleaning up after executing
    close(pipefd[0]);
    close(pipefd[1]);

    int status1, status2;
    waitpid(left_child, &status1, 0);
    waitpid(right_child, &status2, 0);

    // we only care about what exit code has the secod
    if (WIFEXITED(status2)) {
        return WEXITSTATUS(status2);
    }
    return status2; /*: Replace with actual exit status. */
}

/**
 * Parse and execute a command.
 */
int parse_command(command_t *c, int level, command_t *father)
{
	/* : sanity checks */

	if (c->op == OP_NONE) {
		/*: Execute a simple command. */
        int ret = parse_simple(c->scmd, level, father);

		return ret; /* Replace with actual exit code of command. */
	}

	switch (c->op) {
	case OP_SEQUENTIAL:
		/*: Execute the commands one after the other. */
        parse_command(c->cmd1, level + 1, c);

        // we only care about what exit code has the secod
        return parse_command(c->cmd2, level + 1, c);

	case OP_PARALLEL:
		/* : Execute the commands simultaneously. */
        int ret = run_in_parallel(c->cmd1, c->cmd2, level + 1, c);
        return ret;

	case OP_CONDITIONAL_NZERO: {
		/*: Execute the second command only if the first one
		 * returns non zero.
		 */
        int first_return = parse_command(c->cmd1, level + 1, c);

        if (first_return != 0) {
            // if second will run
            // we only care about what exit code has the secod
            return parse_command(c->cmd2, level + 1, c);
        }
        // else return first
        return first_return;
    }
	case OP_CONDITIONAL_ZERO: {
		/*: Execute the second command only if the first one
		 * returns zero.
		 */
        int first_return = parse_command(c->cmd1, level + 1, c);

        if (first_return == 0) {
            // if second will run
            // we only care about what exit code has the secod
            return parse_command(c->cmd2, level + 1, c);
        }
        // else return first
        return first_return;
    }
	case OP_PIPE:
		/* Redirect the output of the first command to the
		 * input of the second.
		 */
        ret = run_on_pipe(c->cmd1, c->cmd2, level + 1, c);
        return ret;

	default:
		return SHELL_EXIT;
	}

	return -1; /* Replace with actual exit code of command. */
}
