#!/bin/bash

MAQUINA=$1

if [ -z "$MAQUINA" ]; then
  echo "Uso: ./run.sh A|B"
  exit 1
fi

DIR="./resultados"
mkdir -p "$DIR"

# Função para rodar 30 vezes
run_30() {
  local algoritmo=$1
  local entrada=$2
  local nome=$3

  for i in $(seq 1 30); do
    ./scheduler $algoritmo $entrada "$DIR/${nome}_run${i}.txt"
  done
}

# Cenário ESPERADO
#run_30 1 entrada-esperado.txt "res_SJF_esperado_Maquina${MAQUINA}"
# run_30 2 entrada-esperado.txt "res_RR_esperado_Maquina${MAQUINA}"
run_30 3 entrada-esperado.txt "res_Prioridade_esperado_Maquina${MAQUINA}"

# Cenário INESPERADO
# run_30 1 entrada-inesperado.txt "res_SJF_inesperado_Maquina${MAQUINA}"
# run_30 2 entrada-inesperado.txt "res_RR_inesperado_Maquina${MAQUINA}"
run_30 3 entrada-inesperado.txt "res_Prioridade_inesperado_Maquina${MAQUINA}"