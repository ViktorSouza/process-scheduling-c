import random

def salvar_trace(filename, processos):
    with open(filename, 'w') as f:
        for p in processos:
            f.write(f"{p['nome']} {p['deadline']} {p['t0']} {p['dt']}\n")

def gerar_esperado():
    # Cenário: Muitos processos curtos com deadlines apertados chegando juntos
    # Prioridade deve ganhar ao escolher quem está mais perto de estourar o prazo.
    processos = []
    tempo_total_dt = 0
    for i in range(40):
        t0 = random.randint(0, 5)
        dt = round(random.uniform(1.0, 2.5), 1)
        if tempo_total_dt + dt > 115: break
        tempo_total_dt += dt
        # Deadline muito próximo do t0 + dt
        deadline = int(t0 + dt + random.uniform(0.5, 2.0))
        processos.append({"nome": f"exp{i}", "deadline": deadline, "t0": t0, "dt": dt})
    return processos

def gerar_inesperado():
    # Cenário: Processos longos chegando primeiro com deadlines folgados.
    # SJF pode se sair melhor ou igual se os processos curtos chegarem depois.
    processos = []
    tempo_total_dt = 0
    for i in range(30):
        t0 = i * 2 # Espaçados
        dt = round(random.uniform(2.0, 4.0), 1)
        if tempo_total_dt + dt > 115: break
        tempo_total_dt += dt
        deadline = int(t0 + dt + 20) # Deadline bem folgado
        processos.append({"nome": f"unexp{i}", "deadline": deadline, "t0": t0, "dt": dt})
    return processos

salvar_trace("entrada-esperado.txt", gerar_esperado())
salvar_trace("entrada-inesperado.txt", gerar_inesperado())
print("Arquivos entrada-esperado.txt e entrada-inesperado.txt gerados!")
