import os
import sys
import json
import subprocess
import time
from pathlib import Path

import streamlit as st

PROJECT_DIR = Path(__file__).parent
APP_BINARY  = PROJECT_DIR / ("app.exe" if sys.platform == "win32" else "app")

st.set_page_config(page_title="Stack Overflow Search", layout="wide")
st.title("Stack Overflow Search")
st.caption("Инвертированный индекс на AVL / Red-Black / B-tree")

col_left, col_right = st.columns([3, 1])

with col_left:
    query = st.text_input("Поисковый запрос", placeholder="python list sort")

with col_right:
    tree_type = st.selectbox("Структура данных", ["avl", "rb", "btree"])

search_clicked = st.button("Найти", use_container_width=True)

if search_clicked:
    if not query.strip():
        st.warning("Введите запрос")
    elif not APP_BINARY.exists():
        st.error(f"Бинарник не найден: {APP_BINARY}\nСоберите проект: `make app`")
    else:
        with st.spinner("Поиск..."):
            t0 = time.monotonic()
            idx_path = f"data/index_{tree_type}.txt"
            cmd = [
                str(APP_BINARY),
                "search",
                f"--type={tree_type}",
                f"--index={idx_path}",
                "--json",
                query,
            ]
            proc = subprocess.run(
                cmd,
                capture_output=True,
                text=True,
                timeout=120,
                cwd=str(PROJECT_DIR),   # запускаем из папки проекта
            )
            wall_ms = (time.monotonic() - t0) * 1000

        if proc.returncode != 0:
            st.error(
                f"Exit code: {proc.returncode}\n\n"
                f"STDERR:\n```\n{proc.stderr}\n```\n\n"
                f"STDOUT:\n```\n{proc.stdout}\n```"
            )
        else:
            data: dict = {}
            try:
                data = json.loads(proc.stdout)
            except json.JSONDecodeError:
                st.error(f"Не удалось распарсить вывод:\n```\n{proc.stdout[:1000]}\n```")
                st.stop()

            total   = data.get("total", 0)
            idx_ms  = data.get("time_ms", wall_ms)
            results = data.get("results", [])

            st.write(f"**Найдено:** {total} документов &nbsp;|&nbsp; **Время:** {idx_ms:.1f} мс")

            if not results:
                st.info("Ничего не найдено")
            else:
                for i, r in enumerate(results[:10], 1):
                    with st.expander(f"{i}. {r.get('title', '—')}"):
                        cols = st.columns([1, 1])
                        cols[0].write(f"**Doc ID:** {r.get('doc_id', '—')}")
                        cols[1].write(f"**Score:** {r.get('score', '—')}")