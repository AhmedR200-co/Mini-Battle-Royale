# -*- coding: utf-8 -*-
"""Streamlit showcase for Mini Battle Royale (Win32 + OpenGL desktop game).

It's a native desktop game, so this page renders the project README and build
steps. Run:  streamlit run streamlit_app.py
"""
import pathlib

import streamlit as st

st.set_page_config(page_title="Mini Battle Royale — Showcase", page_icon="🔫", layout="wide")
st.title("🔫 Mini Battle Royale")
st.caption("Pure Win32 + OpenGL 1.1 fixed-function · no external libs · static .exe")

st.info(
    "This is a native Windows desktop game (plain Win32 + OpenGL). It runs locally, "
    "not in the browser — this page is the project showcase."
)

st.subheader("Build (MinGW)")
st.code(
    "g++ main.cpp -o main.exe -lopengl32 -lgdi32 -luser32 -static",
    language="bash",
)
st.caption("`net.h` needs the Steamworks SDK (USE_STEAM); it is safely skipped for local play.")

readme = pathlib.Path("README.md")
st.subheader("README")
if readme.exists():
    st.markdown(readme.read_text(encoding="utf-8"))
else:
    st.markdown("_No README found in this repository._")
