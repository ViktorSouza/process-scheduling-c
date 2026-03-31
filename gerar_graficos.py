import matplotlib.pyplot as plt
import numpy as np

def parse_output(filename):
    deadlines_met = 0
    preemptions = 0
    try:
        with open(filename, 'r') as f:
            lines = f.readlines()
            if not lines: return 0, 0
            # A última linha é a contagem de preempções
            preemptions = int(lines[-1].strip())
            # As outras linhas são os processos
            for line in lines[:-1]:
                parts = line.split()
                if parts and parts[0] == '1':
                    deadlines_met += 1
    except FileNotFoundError:
        print(f"Aviso: {filename} não encontrado. Usando dados fictícios para exemplo.")
        return np.random.randint(5, 20), np.random.randint(10, 100)
    return deadlines_met, preemptions

def plotar_8_graficos():
    algoritmos = ['SJF', 'RR', 'Prioridade']
    maquinas = ['Máquina A', 'Máquina B']
    entradas = ['esperado', 'inesperado']
    metricas = ['Deadlines Cumpridos', 'Preempções']

    # Criando a estrutura de 8 gráficos (4 por métrica)
    fig, axes = plt.subplots(4, 2, figsize=(12, 18))
    fig.subplots_adjust(hspace=0.4, wspace=0.3)
    
    idx = 0
    for m_name in maquinas:
        for e_name in entradas:
            # Coleta dados (Exemplo de nomes de arquivos que você deve gerar)
            data_met = []
            data_pre = []
            for alg in algoritmos:
                fname = f"res_{alg}_{e_name}_{m_name.replace(' ', '')}.txt"
                met, pre = parse_output(fname)
                data_met.append(met)
                data_pre.append(pre)
            
            # Gráfico de Deadlines
            ax_d = axes[idx, 0]
            ax_d.bar(algoritmos, data_met, color=['blue', 'green', 'red'])
            ax_d.set_title(f"Deadlines - {m_name} ({e_name})")
            ax_d.set_ylabel("Qtd Processos")

            # Gráfico de Preempções
            ax_p = axes[idx, 1]
            ax_p.bar(algoritmos, data_pre, color=['blue', 'green', 'red'])
            ax_p.set_title(f"Preempções - {m_name} ({e_name})")
            ax_p.set_ylabel("Total")
            
            idx += 1

    plt.tight_layout()
    plt.savefig("graficos_ep1.png")
    print("Gráficos salvos em graficos_ep1.png!")

if __name__ == "__main__":
    plotar_8_graficos()
