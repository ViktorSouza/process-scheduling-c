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
        dt = round(random.uniform(1.0, 4.5), 1)
        if tempo_total_dt + dt > 115: break
        tempo_total_dt += dt
        # Deadline muito próximo do t0 + dt
        deadline = int(t0 + dt + random.uniform(0, 1.5))
        processos.append({"nome": f"exp{i}", "deadline": deadline, "t0": t0, "dt": dt})
    return processos

def gerar_inesperado():
    # Cenário: Processos curtos chegando primeiro com prazos muito generosos.
    # O SJF brilhará porque terminará tudo sem precisar de preempções (custo zero).
    processos = []
    tempo_total_dt = 0
    
    for i in range(30):
        # Chegadas mais espalhadas para diminuir a disputa simultânea pelos núcleos
        t0 = i * 2 
        
        # Processos com tempos de execução variados, mas não excessivos
        dt = round(random.uniform(1.0, 3.5), 1)
        
        if tempo_total_dt + dt > 115: 
            break
            
        tempo_total_dt += dt
        
        # Deadlines "infinitos" ou muito largos:
        # Isso garante que QUALQUER algoritmo cumpra o prazo, 
        # mas o SJF vencerá na métrica de "menos preempções".
        deadline = int(t0 + dt + random.uniform(20, 40))
        
        processos.append({
            "nome": f"unexp{i}", 
            "deadline": deadline, 
            "t0": t0, 
            "dt": dt
        })
        
    return processos

salvar_trace("entrada-esperado.txt", gerar_esperado())
salvar_trace("entrada-inesperado.txt", gerar_inesperado())
print("Arquivos entrada-esperado.txt e entrada-inesperado.txt gerados!")
