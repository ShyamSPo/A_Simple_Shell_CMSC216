/* 
Shyam POlisetty
Directory ID - spoliset
UID - 119822999
*/

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <string.h>
#include "command.h"
#include "executor.h"

#define OPEN_FLAGS (O_WRONLY | O_TRUNC | O_CREAT)
#define DEF_MODE 0664
#define EX_OSERR 1

static int execute_aux(struct tree *t, int input_fd, int output_fd);
static int redirection_func(int *input_fd, int *output_fd, const char *input_file, const char *output_file);

int execute(struct tree *t) {
   return execute_aux(t, STDIN_FILENO, STDOUT_FILENO);
}

static int execute_aux(struct tree *node, int input_fd, int output_fd) {
   int status = 0;
   pid_t pid;
   char *dir;
   int fd_temp;
   int pipefd[2];
   int to_return;
   int status_child;
   
   if(node == NULL) {
      return 0;
   }

   if(node->conjunction == NONE) {
      if(strcmp(node->argv[0], "exit") == 0) {
         exit(0);
      } else if(strcmp(node->argv[0], "cd") == 0) {
         if(node->argv[1]) {
            dir = node->argv[1];
         } else {
            dir = getenv("HOME");
         }

         if(chdir(dir) < 0) {
            perror(dir);
            return 1;
         }
         return 0;
      }

      pid = fork();

      if(pid < 0) {
         perror("fork");
         exit(EX_OSERR);
      }

      if(pid == 0) {
         redirection_func(&input_fd, &output_fd, node->input, node->output);

         execvp(node->argv[0], node->argv);
         fprintf(stderr, "Failed to execute %s\n", node->argv[0]);
         fflush(stderr);
         exit(EX_OSERR);
      }  

      if(input_fd != STDIN_FILENO) {
         close(input_fd);
      }

      if(output_fd != STDOUT_FILENO) {
         close(output_fd);
      }

      waitpid(pid, &status, 0);
      return WEXITSTATUS(status);
   }

   if(node->conjunction == PIPE) {
      if(node->right && node->right->input) {
         printf("Ambiguous input redirect.\n");
         return 1;
      }
      
      if(node->left && node->left->output) {
         printf("Ambiguous output redirect.\n");
         return 1;
      }

      if(pipe(pipefd) < 0) {
         perror("pipe");
         exit(EX_OSERR);
      }

      pid = fork();

      if(pid < 0) {
         close(pipefd[0]);
         close(pipefd[1]);
         perror("fork");
         exit(EX_OSERR);
      }

      if(pid == 0) {
         close(pipefd[0]);
         to_return = execute_aux(node->left, input_fd, pipefd[1]);
         close(pipefd[1]);
         exit(to_return);
      }

      close(pipefd[1]);
      status = execute_aux(node->right, pipefd[0], output_fd);
      close(pipefd[0]);

      waitpid(pid, &status_child, 0);
      if(WEXITSTATUS(status_child) != 0) {
         return WEXITSTATUS(status_child);
      }
      return status;
   }
   
   if(node->conjunction == AND) {
      status = execute_aux(node->left, input_fd, output_fd);
      if(status != 0) {
         return status;
      }
      return execute_aux(node->right, input_fd, output_fd);
   }

   if(node->conjunction == SUBSHELL) {
      pid = fork();

      if(pid < 0) {
         perror("fork");
         exit(EX_OSERR);
      }

      if(pid == 0) {
         to_return = execute_aux(node->left, input_fd, output_fd);
         exit(to_return);
      }

      if(input_fd != STDIN_FILENO) {
         close(input_fd);
      }

      if(output_fd != STDOUT_FILENO) {
         close(output_fd);
      }

      waitpid(pid, &status, 0);
      return WEXITSTATUS(status);
   }

   return 1;
}

static int redirection_func(int *input_fd, int *output_fd, const char *input_file, const char *output_file) {
   if(*input_fd != STDIN_FILENO) {
      if(dup2(*input_fd, STDIN_FILENO) < 0) {
         perror("dup2 input");
         return EX_OSERR;
      }
      close(*input_fd);
   }

   if(*output_fd != STDOUT_FILENO) {
      if(dup2(*output_fd, STDOUT_FILENO) < 0) {
         perror("dup2 output");
         return EX_OSERR;
      }
      close(*output_fd);
   }
   
   if(input_file) {
      int fd = open(input_file, O_RDONLY);
      if(fd < 0) {
         perror("open input");
         return EX_OSERR;
      }
      if(dup2(fd, STDIN_FILENO) < 0) {
         perror("dup2 input");
         close(fd);
         return EX_OSERR;
      }
      close(fd);
   }

   if(output_file) {
      int fd = open(output_file, OPEN_FLAGS, DEF_MODE);
      if (fd < 0) {
         perror("open output");
         return EX_OSERR;
      }
      if(dup2(fd, STDOUT_FILENO) < 0) {
         perror("dup2 output");
         close(fd);
         return EX_OSERR;
      }
      close(fd);
   }

   return 0;  
}