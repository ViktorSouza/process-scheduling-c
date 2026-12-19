import random


def save_trace(filename, processes):
    with open(filename, 'w') as f:
        for p in processes:
            f.write(f"{p['name']} {p['deadline']} {p['t0']} {p['dt']}\n")


def generate_expected():
    # Scenario: Many short processes with tight deadlines arriving together.
    # Priority should win by selecting the process closest to missing its deadline.

    processes = []
    total_execution_time = 0

    for i in range(40):
        t0 = random.randint(0, 5)
        dt = round(random.uniform(1.0, 4.5), 1)

        if total_execution_time + dt > 115:
            break

        total_execution_time += dt

        # Deadline very close to t0 + dt.
        deadline = int(t0 + dt + random.uniform(0, 1.5))

        processes.append({
            "name": f"exp{i}",
            "deadline": deadline,
            "t0": t0,
            "dt": dt
        })

    return processes


def generate_unexpected():
    # Scenario: Short processes arriving first with very generous deadlines.
    # SJF should perform well because it will finish everything without
    # requiring preemptions (zero cost).

    processes = []
    total_execution_time = 0

    for i in range(30):

        # More widely spaced arrivals to reduce simultaneous competition for CPU cores.
        t0 = i * 2

        # Processes with varying execution times, but not excessively long.
        dt = round(random.uniform(1.0, 3.5), 1)

        if total_execution_time + dt > 115:
            break

        total_execution_time += dt

        # "Infinite" or very generous deadlines:
        # This ensures that ANY algorithm meets the deadlines,
        # but SJF should win in terms of "fewer preemptions".

        deadline = int(t0 + dt + random.uniform(20, 40))

        processes.append({
            "name": f"unexp{i}",
            "deadline": deadline,
            "t0": t0,
            "dt": dt
        })

    return processes


save_trace("input-expected.txt", generate_expected())
save_trace("input-unexpected.txt", generate_unexpected())

print("Files input-expected.txt and input-unexpected.txt generated!")