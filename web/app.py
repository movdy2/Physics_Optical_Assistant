"""
Simple Flask web UI for the University IT Management System simulation.
Wraps the original C++ binary without modifying its source files.
"""

import os
import subprocess
import tempfile
import re
from flask import Flask, render_template, request, jsonify

app = Flask(__name__)

# Path to the C++ binary (compiled from it_system/)
IT_SYSTEM_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "it_system")
BINARY_PATH = os.path.join(IT_SYSTEM_DIR, "it_support")

SAMPLE_INPUT = """3
CSAI LAB1 ADMIN
3
B 3
B 4
H 5
1 2
4
NR 1 1 1 1
SR 1 2 2 3
UR 1 3 3 1 9
NR 2 4 2 1
1
3 4
"""


def ensure_compiled():
    """Compile the C++ project if the binary doesn't exist."""
    if not os.path.exists(BINARY_PATH):
        result = subprocess.run(
            ["make"],
            cwd=IT_SYSTEM_DIR,
            capture_output=True,
            text=True,
            timeout=30,
        )
        if result.returncode != 0:
            return False, result.stderr
    return True, ""


def run_simulation(input_text, mode="silent"):
    """Run the simulation binary with the given input text."""
    ok, err = ensure_compiled()
    if not ok:
        return {"error": f"Compilation failed: {err}"}

    # Write input to a temp file
    with tempfile.NamedTemporaryFile(mode="w", suffix=".txt", delete=False, dir=IT_SYSTEM_DIR) as f:
        f.write(input_text)
        input_file = f.name

    output_file = input_file + ".out"

    try:
        # Run in silent mode to get the output file
        if mode == "silent":
            cmd = [BINARY_PATH, "-s", input_file, output_file]
        else:
            cmd = [BINARY_PATH, "-i", input_file, output_file]

        # For interactive mode, pipe newlines to advance through minutes
        stdin_data = "\n" * 500 if mode == "interactive" else None

        result = subprocess.run(
            cmd,
            capture_output=True,
            text=True,
            timeout=30,
            input=stdin_data,
            cwd=IT_SYSTEM_DIR,
        )

        stdout = result.stdout
        stderr = result.stderr

        # Read the output file if it was created
        output_content = ""
        if os.path.exists(output_file):
            with open(output_file, "r") as f:
                output_content = f.read()

        # Parse the interactive minute-by-minute output
        minutes = parse_minutes(stdout)

        # Parse the output file for the table and stats
        table, stats = parse_output(output_content)

        return {
            "success": True,
            "stdout": stdout,
            "stderr": stderr,
            "output": output_content,
            "minutes": minutes,
            "table": table,
            "stats": stats,
        }

    except subprocess.TimeoutExpired:
        return {"error": "Simulation timed out (30s limit)."}
    except Exception as e:
        return {"error": str(e)}
    finally:
        # Clean up temp files
        for f in [input_file, output_file]:
            if os.path.exists(f):
                os.unlink(f)


def parse_minutes(stdout):
    """Parse the interactive output into structured minute data."""
    minutes = []
    blocks = re.split(r"----- Minute (\d+) -----", stdout)

    for i in range(1, len(blocks), 2):
        minute_num = int(blocks[i])
        content = blocks[i + 1] if i + 1 < len(blocks) else ""

        minute_data = {"minute": minute_num}

        # Parse each line
        for line in content.strip().split("\n"):
            line = line.strip()
            if line.startswith("Press Enter"):
                continue
            if line.startswith("Waiting UR"):
                minute_data["waiting_ur"] = line.split(":", 1)[1].strip() if ":" in line else ""
            elif line.startswith("Waiting SR"):
                minute_data["waiting_sr"] = line.split(":", 1)[1].strip() if ":" in line else ""
            elif line.startswith("Waiting NR"):
                minute_data["waiting_nr"] = line.split(":", 1)[1].strip() if ":" in line else ""
            elif line.startswith("Available"):
                minute_data["available"] = line.split(":", 1)[1].strip() if ":" in line else ""
            elif line.startswith("Working"):
                minute_data["working"] = line.split(":", 1)[1].strip() if ":" in line else ""
            elif line.startswith("Completed"):
                minute_data["completed"] = line.split(":", 1)[1].strip() if ":" in line else ""

        minutes.append(minute_data)

    return minutes


def parse_output(output_text):
    """Parse the output file into table rows and statistics."""
    if not output_text:
        return [], {}

    lines = output_text.strip().split("\n")
    table = []
    stats = {}

    # Parse table (first line is header)
    in_table = False
    for line in lines:
        line = line.strip()
        if not line:
            in_table = False
            continue
        if line.startswith("FT RID"):
            in_table = True
            continue
        if in_table:
            parts = line.split()
            if len(parts) >= 8:
                try:
                    table.append({
                        "ft": int(parts[0]),
                        "rid": int(parts[1]),
                        "qt": int(parts[2]),
                        "wt": int(parts[3]),
                        "st": int(parts[4]),
                        "at": int(parts[5]),
                        "tid": int(parts[6]),
                        "lid": int(parts[7]),
                    })
                except ValueError:
                    in_table = False
            else:
                in_table = False
        elif ":" in line:
            key, val = line.split(":", 1)
            stats[key.strip()] = val.strip()

    return table, stats


def build_input_text(data):
    """Build the input file text from form data."""
    lines = []

    # Locations
    loc_codes = data.get("loc_codes", "").strip().split()
    lines.append(str(len(loc_codes)))
    lines.append(" ".join(loc_codes))

    # Problem configs
    pc_cats = data.getlist("pc_category")
    pc_durs = data.getlist("pc_duration")
    lines.append(str(len(pc_cats)))
    for cat, dur in zip(pc_cats, pc_durs):
        lines.append(f"{cat} {dur}")

    # Technicians
    st_count = data.get("st_count", "0")
    gt_count = data.get("gt_count", "0")
    lines.append(f"{st_count} {gt_count}")

    # Requests
    req_types = data.getlist("req_type")
    req_qts = data.getlist("req_qt")
    req_rids = data.getlist("req_rid")
    req_lids = data.getlist("req_lid")
    req_pcs = data.getlist("req_pc")
    req_prs = data.getlist("req_pr")

    lines.append(str(len(req_types)))
    for i, (rtype, qt, rid, lid, pc) in enumerate(zip(req_types, req_qts, req_rids, req_lids, req_pcs)):
        line = f"{rtype} {qt} {rid} {lid} {pc}"
        if rtype == "UR":
            pr = req_prs[i] if i < len(req_prs) else "0"
            line += f" {pr}"
        lines.append(line)

    # Cancellations
    cancel_cts = data.getlist("cancel_ct")
    cancel_rids = data.getlist("cancel_rid")
    lines.append(str(len(cancel_cts)))
    for ct, rid in zip(cancel_cts, cancel_rids):
        if ct and rid:
            lines.append(f"{ct} {rid}")

    return "\n".join(lines) + "\n"


@app.route("/")
def index():
    return render_template("index.html", sample_input=SAMPLE_INPUT.strip())


@app.route("/run", methods=["POST"])
def run():
    content_type = request.content_type or ""

    if "application/json" in content_type:
        data = request.get_json()
        input_text = data.get("input_text", "")
        mode = data.get("mode", "interactive")
    else:
        # Form data
        if request.form.get("input_mode") == "raw":
            input_text = request.form.get("raw_input", "")
        else:
            input_text = build_input_text(request.form)
        mode = request.form.get("mode", "interactive")

    if not input_text.strip():
        return jsonify({"error": "No input provided."}), 400

    result = run_simulation(input_text, mode)
    if "error" in result:
        return jsonify(result), 400

    return jsonify(result)


@app.route("/sample")
def sample():
    return jsonify({"input": SAMPLE_INPUT.strip()})


if __name__ == "__main__":
    ensure_compiled()
    app.run(host="0.0.0.0", port=5000, debug=True)
