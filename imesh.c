#include <signal.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include<signal.h>
#include<readline/readline.h>
#include<readline/history.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <errno.h>


void exibe_prompt(){
	char* user = getlogin();
	char computer[1024];
	char dir[1024];
	gethostname(computer,1024); // Valor grande para tankar o nome do host
	getcwd(dir, 1024); // o diretorio copiei do pwd que usei embaixo
	printf("[%s@%s:%s]$ ",user,computer,dir);
}

void leComando(char** comando, char* parametros[]){
	using_history();
	char *linha = readline("");

	if (linha && *linha) {
		add_history(linha); // Adiciona ao histórico para usar as setinhas cima/baixo 
	}
	*comando = strtok(linha, " "); // "Quebra" a string em diversos pedaços, usando o espaço como corte

	int i = 0;
	while ((parametros[i] = strtok(NULL, " ")) != NULL) i++;
	parametros[i] = NULL;
	// One line para pegar os parâmetros :D


}

int main(){
	static char *variaveisAmbiente[] = { NULL };	

	while (1) {
		exibe_prompt();
		int status;

		char* parametros[100];
		parametros[99] = NULL;
		char* comando;


		leComando(&comando, parametros);
		if (comando == NULL) continue; // se o comando for vazio, volta para o início do while

		if ((status = fork()) != 0) {
			/* Codigo do pai */
			waitpid(-1,&status,0);
		} else {
			if(strcmp(comando, "pwd")==0){
				char buf[100];
				getcwd(buf, 100);
				printf("%s\n",buf);
			}else if(strcmp(comando,"date")==0){ // Isto é, se o comando é epochtime
				struct timeval tv;
				gettimeofday(&tv,NULL);
				printf("%ld\n",tv.tv_sec);
			}else if(strcmp(comando,"kill") == 0){
				// TODO implementar
				if (parametros[0] != NULL && parametros[1] != NULL) {
					int sig = atoi(parametros[0]+1); // +1 para tirar o -
					__pid_t pid = atoi(parametros[1]);
					if(kill(pid,sig)!= 0){
						int err = errno;
						printf("imesh: kill: (%d) - %s\n", pid, strerror(err));
					}
				}
			}
			else{
				execve(comando, parametros, variaveisAmbiente);
			}
			exit(0);
		}
	}
	return 0;
}
