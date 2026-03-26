#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include<readline/readline.h>
#include<readline/history.h>
#include <sys/wait.h>
#include <sys/time.h>


void exibe_prompt(){
	printf("HEY!");
}

void leComando(char** comando, char* parametros[]){
	using_history();
	char *linha = readline("[usuario@computador:diretorio]$ ");

	if (linha && *linha) {
		add_history(linha); // Adiciona ao histórico para usar as setinhas cima/baixo 
	}
	*comando = strtok(linha, " "); // "Quebra" a string em diversos pedaços, usando o espaço como corte

	int i = 0;
	while ((parametros[++i] = strtok(NULL, " ")) != NULL && ++i < 63); // One line para pegar os parâmetros :D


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
			}else if(strcmp(comando,"kill")){
				// TODO implementar
			}
			else{
				execve(comando, parametros, variaveisAmbiente);
			}

		}
	}
	return 0;
}
