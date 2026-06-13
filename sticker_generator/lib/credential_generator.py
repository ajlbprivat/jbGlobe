import argparse
import secrets
import os

# expected '\n' at end of file
credentials_filename = "credentials.txt"

def generate_code():
    alphabet = "abcdefghijklmnopqrstuvwxyz234567"
    raw = ''.join(secrets.choice(alphabet) for _ in range(12))
    return f"{raw[0:4]}-{raw[4:8]}-{raw[8:12]}"

def generate_batch(n):

    # find last id
    last_id = -1
    if os.path.exists(credentials_filename):
        last_line = None
        with open(credentials_filename, "r") as f:
            for line in f:
                stripped = line.strip()
                if stripped:  # avoid empty line
                    last_line = stripped
            last_id = int(last_line[:4])
    
    if last_id + n > 9999:
        raise ValueError(f"can't handle index > 9999 (would go up to: {last_id + n})")

    credentials_list = []
    with open(credentials_filename, "a") as f:
        if last_id == -1:  # new file -> add header
            f.write("id   user                pass           registered\n")
        for i in range(last_id + 1, last_id + 1 + n):
            user = f"{i:04d}-{generate_code()}"
            pw = generate_code()
            credentials_list.append((i, user, pw))
            f.write(f"{i:04d} {user} {pw} 0\n")

    return credentials_list

def get_batch(start_id, end_id):
    credentials_list = []
    if start_id > end_id:
        raise ValueError(f"start_id > end_id ({start_id} > {end_id})")
    with open(credentials_filename, "r") as f:
        next(f)  # skip header line
        found_start = False
        for line in f:
            i = int(line[:4])
            if not found_start and i == start_id:
                found_start = True
            if found_start:
                parts = line[5:].split(' ')
                user = parts[0]
                pw = parts[1]
                credentials_list.append((i, user, pw))
            if i == end_id:
                break
    return credentials_list
