# Variáveis de compilação
CC = gcc
CFLAGS = -Wall -O3 -g
LDFLAGS = -lreadline -lpthread -lm

# Nomes dos executáveis
TARGET_SHELL = imesh
TARGET_SIM = scheduler

# Arquivos fonte
SRC_SHELL = ./src/imesh.c
SRC_SIM = ./src/scheduler.c ./src/priority_queue.c

# Regra padrão: gera ambos os executáveis
all: $(TARGET_SHELL) $(TARGET_SIM)

# Compilação do Shell imesh
$(TARGET_SHELL): $(SRC_SHELL)
	$(CC) $(CFLAGS) $(SRC_SHELL) -o $(TARGET_SHELL) -lreadline

# Compilação do Simulador
$(TARGET_SIM): $(SRC_SIM)
	$(CC) $(CFLAGS) $(SRC_SIM) -o $(TARGET_SIM) -lpthread -lm

# Regra para limpar os arquivos gerados
clean:
	rm -f $(TARGET_SHELL) $(TARGET_SIM) *.o

# Regra para rodar o shell (opcional, para facilidade)
run: all
	./$(TARGET_SHELL)