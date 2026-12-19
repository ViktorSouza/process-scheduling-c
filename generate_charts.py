import matplotlib.pyplot as plt
import numpy as np
import os
import glob

DIR = "./results"

# --- COLORS ---
COLORS = {
    "SJF": "#4C72B0",
    "RR": "#55A868",
    "Priority": "#C44E52"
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


def calculate_mean_std(values):
    values = np.array([v for v in values if v is not None])

    if len(values) == 0:
        return 0, 0

    return np.mean(values), np.std(values)


def collect_algorithm_data(base_name):

    deadlines, preemptions = [], []

    files = glob.glob(f"{DIR}/{base_name}_run*.txt")

    print(f"{DIR}/{base_name}_run*.txt")
    print(glob.glob(f"{DIR}/{base_name}_run*.txt"))

    for filename in files:

        result = parse_output(filename)

        if result:
            d, p = result
            deadlines.append(d)
            preemptions.append(p)

    return calculate_mean_std(deadlines), calculate_mean_std(preemptions)


def collect_data(machine_name, scenario_name):

    algorithms = ["SJF", "RR", "Priority"]

    deadlines_data, deadlines_errors = [], []
    preemptions_data, preemptions_errors = [], []

    for algorithm in algorithms:

        base = f"res_{algorithm}_{scenario_name.lower()}_{machine_name.replace(' ', '')}"

        (d_mean, d_std), (p_mean, p_std) = collect_algorithm_data(base)

        deadlines_data.append(d_mean)
        deadlines_errors.append(d_std)

        preemptions_data.append(p_mean)
        preemptions_errors.append(p_std)

    return algorithms, deadlines_data, deadlines_errors, preemptions_data, preemptions_errors


def plot_scenario(scenario_name):

    machines = ["Machine A", "Machine B"]

    fig_d, axs_d = plt.subplots(1, 2, figsize=(12, 5))
    fig_p, axs_p = plt.subplots(1, 2, figsize=(12, 5))

    fig_d.patch.set_facecolor("white")
    fig_p.patch.set_facecolor("white")

    for i, machine_name in enumerate(machines):

        algorithms, deadlines_data, deadlines_errors, preemptions_data, preemptions_errors = collect_data(
            machine_name, scenario_name
        )

        # --- DEADLINES ---
        ax = axs_d[i]
        ax.set_facecolor("white")

        for j, algorithm in enumerate(algorithms):
            ax.bar(
                algorithm,
                deadlines_data[j],
                yerr=deadlines_errors[j],
                capsize=5,
                color=COLORS[algorithm],
                label=algorithm if i == 0 else ""
            )

        ax.set_title(machine_name)
        ax.set_ylabel("Deadlines Met")
        ax.grid(axis='y', linestyle='--', alpha=0.3)

        # --- PREEMPTIONS ---
        ax = axs_p[i]
        ax.set_facecolor("white")

        for j, algorithm in enumerate(algorithms):
            ax.bar(
                algorithm,
                preemptions_data[j],
                yerr=preemptions_errors[j],
                capsize=5,
                color=COLORS[algorithm],
                label=algorithm if i == 0 else ""
            )

        ax.set_title(machine_name)
        ax.set_ylabel("Preemptions")
        ax.grid(axis='y', linestyle='--', alpha=0.3)

    # --- TITLES ---
    fig_d.suptitle(
        f"{scenario_name} - Deadlines Met",
        fontsize=16,
        weight='bold'
    )

    fig_p.suptitle(
        f"{scenario_name} - Preemptions",
        fontsize=16,
        weight='bold'
    )

    # --- LEGENDS ---
    for fig in [fig_d, fig_p]:
        fig.legend(
            COLORS.keys(),
            loc="lower center",
            ncol=3,
            bbox_to_anchor=(0.5, -0.05)
        )

        fig.tight_layout(rect=[0, 0.05, 1, 1])

    os.makedirs("slide_graphs", exist_ok=True)

    fig_d.savefig(
        f"slide_graphs/{scenario_name}_Deadlines.png",
        dpi=300,
        bbox_inches='tight'
    )

    fig_p.savefig(
        f"slide_graphs/{scenario_name}_Preemptions.png",
        dpi=300,
        bbox_inches='tight'
    )

    plt.close(fig_d)
    plt.close(fig_p)


def main():

    for scenario in ["Expected", "Unexpected"]:
        plot_scenario(scenario)

    print("Graphs generated with mean and standard deviation for all algorithms.")


if __name__ == "__main__":
    main()