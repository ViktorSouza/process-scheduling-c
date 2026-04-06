import matplotlib.pyplot as plt
import numpy as np
import os
import glob

DIR = "./resultados"

# --- CORES ---
CORES = {
    "SJF": "#4C72B0",
    "RR": "#55A868",
    "Prioridade": "#C44E52"
}

def parse_output(filename):
    try:
        with open(filename, 'r') as f:
            lines = f.readlines()
            if not lines:
                return 0, 0
            preemptions = int(lines[-1].strip())
            deadlines_met = sum(
                1 for line in lines[:-1]
                if line.split() and line.split()[0] == '1'
            )
            return deadlines_met, preemptions
    except:
        return None


def media_intervalo(valores):
    valores = np.array([v for v in valores if v is not None])
    if len(valores) == 0:
        return 0, 0
    return np.mean(valores), np.std(valores)


def coletar_algoritmo(base_name):

    mets, pres = [], []

    arquivos = glob.glob(f"{DIR}/{base_name}_run*.txt")
    print(f"{DIR}/{base_name}_run*.txt")
    print(glob.glob(f"{DIR}/{base_name}_run*.txt"))

    for fname in arquivos:

        res = parse_output(fname)
        if res:
            m, p = res
            mets.append(m)
            pres.append(p)

    return media_intervalo(mets), media_intervalo(pres)


def coletar_dados(m_name, e_name):
    algoritmos = ["SJF", "RR", "Prioridade"]

    data_met, err_met = [], []
    data_pre, err_pre = [], []

    for alg in algoritmos:
        base = f"res_{alg}_{e_name.lower()}_{m_name.replace(' ', '')}"
        (m_mean, m_std), (p_mean, p_std) = coletar_algoritmo(base)

        data_met.append(m_mean)
        err_met.append(m_std)

        data_pre.append(p_mean)
        err_pre.append(p_std)

    return algoritmos, data_met, err_met, data_pre, err_pre


def plotar_cenario(e_name):
    maquinas = ["Maquina A", "Maquina B"]

    fig_d, axs_d = plt.subplots(1, 2, figsize=(12, 5))
    fig_p, axs_p = plt.subplots(1, 2, figsize=(12, 5))

    fig_d.patch.set_facecolor("white")
    fig_p.patch.set_facecolor("white")

    for i, m_name in enumerate(maquinas):
        algs, data_met, err_met, data_pre, err_pre = coletar_dados(m_name, e_name)

        # --- DEADLINES ---
        ax = axs_d[i]
        ax.set_facecolor("white")

        for j, alg in enumerate(algs):
            ax.bar(
                alg,
                data_met[j],
                yerr=err_met[j],
                capsize=5,
                color=CORES[alg],
                label=alg if i == 0 else ""
            )

        ax.set_title(m_name)
        ax.set_ylabel("Deadlines")
        ax.grid(axis='y', linestyle='--', alpha=0.3)

        # --- PREEMPÇÕES ---
        ax = axs_p[i]
        ax.set_facecolor("white")

        for j, alg in enumerate(algs):
            ax.bar(
                alg,
                data_pre[j],
                yerr=err_pre[j],
                capsize=5,
                color=CORES[alg],
                label=alg if i == 0 else ""
            )

        ax.set_title(m_name)
        ax.set_ylabel("Preempções")
        ax.grid(axis='y', linestyle='--', alpha=0.3)

    # --- Títulos ---
    fig_d.suptitle(f"{e_name} - Deadlines Cumpridos", fontsize=16, weight='bold')
    fig_p.suptitle(f"{e_name} - Preempções", fontsize=16, weight='bold')

    # --- Legendas (corrigidas) ---
    for fig in [fig_d, fig_p]:
        fig.legend(CORES.keys(), loc="lower center", ncol=3, bbox_to_anchor=(0.5, -0.05))
        fig.tight_layout(rect=[0, 0.05, 1, 1])

    os.makedirs("graficos_slides", exist_ok=True)

    fig_d.savefig(f"graficos_slides/{e_name}_Deadlines.png", dpi=300, bbox_inches='tight')
    fig_p.savefig(f"graficos_slides/{e_name}_Preempcoes.png", dpi=300, bbox_inches='tight')

    plt.close(fig_d)
    plt.close(fig_p)


def main():
    for e in ["Esperado", "Inesperado"]:
        plotar_cenario(e)

    print("Gráficos gerados com média e desvio padrão para todos os algoritmos.")


if __name__ == "__main__":
    main()