#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <readline/readline.h>
#include <readline/history.h>

void exibe_prompt()
{
	char *user = getlogin(); // get the user
	char computer[1024];
	char dir[1024];

	gethostname(computer, 1024);
	getcwd(dir, 1024); // get current directory

	// required formart: [user@host:dir]
	printf("[%s@%s:%s]$ ", user, computer, dir);
}

void leComando(char **linha, char *parametros[])
{
	*linha = readline("");

	if (*linha && **linha)
	{
		add_history(*linha); // add to history (so the user can navigate between previous used commands by using the arrow keys)
	}

	if (*linha == NULL)
		return;

	char *temp = strdup(*linha);
	char *token = strtok(temp, " ");

	int i = 0;
	while (token != NULL)
	{
		parametros[i++] = token;
		token = strtok(NULL, " ");
	}
	parametros[i] = NULL;
}

int main()
{
	char *linha;
	char *parametros[100];
	char *envp[] = {NULL};

	while (1)
	{
		exibe_prompt();
		leComando(&linha, parametros);

		if (linha == NULL)
			break; // if it's something like Ctrl+D
		if (parametros[0] == NULL)
		{
			free(linha);
			continue;
		}

		if (strcmp(parametros[0], "pwd") == 0)
		{
			char buf[1024];
			// Syscall
			if (getcwd(buf, sizeof(buf)) != NULL)
				printf("%s\n", buf);
		}
		else if (strcmp(parametros[0], "date") == 0 && parametros[1] && strcmp(parametros[1], "+%s") == 0)
		{
			struct timeval tv;
			gettimeofday(&tv, NULL); // syscall to epoch time
			printf("%ld\n", tv.tv_sec);
		}
		else if (strcmp(parametros[0], "kill") == 0)
		{
			if (parametros[1] != NULL && parametros[2] != NULL)
			{
				int sig = atoi(parametros[1] + 1); // +1 to ignore the char '-'
				pid_t pid = (pid_t)atoi(parametros[2]);

				if (kill(pid, sig) != 0)
				{ // Syscall kill
					fprintf(stderr, "imesh: kill: (%d) - %s\n", pid, strerror(errno));
				}
			}
		}
		else
		{
			pid_t pid = fork();
			if (pid == 0)
			{
				if (execve(parametros[0], parametros, envp) == -1)
				{
					perror("imesh");
					exit(EXIT_FAILURE);
				}
			}
			else if (pid > 0)
			{
				int status;
				waitpid(pid, &status, 0);
			}
		}

		free(linha);
	}

	return 0;
}
