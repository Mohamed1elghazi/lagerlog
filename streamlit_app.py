import configparser
import os
from pathlib import Path

import mysql.connector
import pandas as pd
import streamlit as st


st.set_page_config(page_title="Lagerbestand", page_icon="L", layout="wide")
st.title("Lagerbestand")
st.caption("Bestandsübersicht aus der Produktionslager-Datenbank")


def read_database_settings():
    config = configparser.ConfigParser()
    config_path = Path(__file__).resolve().with_name("config.ini")
    if config_path.exists():
        config.read(config_path, encoding="utf-8")

    database_config = config["Database"] if config.has_section("Database") else {}
    settings = {
        "host": os.getenv("DB_HOST", database_config.get("host", "127.0.0.1")),
        "port": os.getenv("DB_PORT", database_config.get("port", "3306")),
        "database": os.getenv(
            "DB_NAME", database_config.get("name", "produktionslager")
        ),
        "user": os.getenv("DB_USER", database_config.get("user", "")),
        "password": os.getenv("DB_PASSWORD", database_config.get("password", "")),
    }
    if not settings["user"]:
        raise ValueError(
            "Datenbankbenutzer fehlt. Setze DB_USER oder konfiguriere "
            "den Benutzer in config.ini."
        )
    settings["port"] = int(settings["port"])
    return settings


@st.cache_data(ttl=30)
def load_articles(host, port, database, user, password):
    connection = mysql.connector.connect(
        host=host,
        port=port,
        database=database,
        user=user,
        password=password,
        connection_timeout=5,
        charset="utf8mb4",
    )
    try:
        with connection.cursor(dictionary=True) as cursor:
            cursor.execute("SHOW COLUMNS FROM artikel")
            article_columns = {row["Field"] for row in cursor.fetchall()}
            location_column = (
                "regal_nr" if "regal_nr" in article_columns else "NULL AS regal_nr"
            )
            cursor.execute(
                f"""
                SELECT artikel_id, artikelnummer, bezeichnung, kategorie,
                       bestand, mindestbestand, preis, {location_column}
                FROM artikel
                ORDER BY bezeichnung
                """
            )
            return cursor.fetchall()
    finally:
        connection.close()


def format_euro(value):
    return f"{value:,.2f} €".replace(",", "X").replace(".", ",").replace("X", ".")


with st.sidebar:
    st.header("Filter")
    if st.button("Daten aktualisieren", width="stretch"):
        st.cache_data.clear()
        st.rerun()

try:
    database_settings = read_database_settings()
    articles = load_articles(**database_settings)
except (OSError, configparser.Error, ValueError) as error:
    st.error(f"Datenbankkonfiguration konnte nicht gelesen werden: {error}")
    st.info("Lege eine config.ini anhand der config.example.ini an oder setze DB_USER.")
    st.stop()
except mysql.connector.Error as error:
    st.error(
        "Die Datenbank ist nicht erreichbar oder die Abfrage ist "
        f"fehlgeschlagen: {error}"
    )
    st.info(
        "Prüfe die Verbindung und verwende einen Datenbankbenutzer mit "
        "SELECT-Rechten auf artikel."
    )
    st.stop()

columns = [
    "artikel_id",
    "artikelnummer",
    "bezeichnung",
    "kategorie",
    "bestand",
    "mindestbestand",
    "preis",
    "regal_nr",
]
data = pd.DataFrame(articles, columns=columns)
if data.empty:
    st.info("Die Artikeltabelle enthält noch keine Einträge.")
    st.stop()

data["kategorie"] = data["kategorie"].fillna("Ohne Kategorie").astype(str)
data["bestand"] = pd.to_numeric(data["bestand"], errors="coerce").fillna(0)
data["mindestbestand"] = pd.to_numeric(
    data["mindestbestand"], errors="coerce"
).fillna(0)
data["preis"] = pd.to_numeric(data["preis"], errors="coerce").fillna(0)
data["Lagerwert"] = data["bestand"] * data["preis"]
data["Unter Mindestbestand"] = data["bestand"] < data["mindestbestand"]

with st.sidebar:
    category_options = ["Alle Kategorien"] + sorted(data["kategorie"].unique().tolist())
    selected_category = st.selectbox("Kategorie", category_options)
    only_low_stock = st.checkbox("Nur Artikel unter Mindestbestand")
    search = st.text_input("Suche", placeholder="Artikelnummer oder Bezeichnung")

low_stock_count = int(data["Unter Mindestbestand"].sum())
total_units = int(data["bestand"].sum())
inventory_value = float(data["Lagerwert"].sum())

metric_columns = st.columns(4)
metric_columns[0].metric("Artikel", f"{len(data):,}".replace(",", "."))
metric_columns[1].metric("Unter Mindestbestand", f"{low_stock_count:,}".replace(",", "."))
metric_columns[2].metric("Lagerbestand", f"{total_units:,}".replace(",", "."))
metric_columns[3].metric("Lagerwert", format_euro(inventory_value))

filtered = data
if selected_category != "Alle Kategorien":
    filtered = filtered[filtered["kategorie"] == selected_category]
if only_low_stock:
    filtered = filtered[filtered["Unter Mindestbestand"]]
if search:
    search_mask = (
        filtered["artikelnummer"]
        .fillna("")
        .astype(str)
        .str.contains(search, case=False, regex=False)
        | filtered["bezeichnung"]
        .fillna("")
        .astype(str)
        .str.contains(search, case=False, regex=False)
    )
    filtered = filtered[search_mask]

st.subheader("Artikel")
display_data = filtered[
    [
        "artikelnummer",
        "bezeichnung",
        "kategorie",
        "bestand",
        "mindestbestand",
        "preis",
        "Lagerwert",
        "regal_nr",
    ]
].rename(
    columns={
        "artikelnummer": "Artikelnummer",
        "bezeichnung": "Bezeichnung",
        "kategorie": "Kategorie",
        "bestand": "Bestand",
        "mindestbestand": "Mindestbestand",
        "preis": "Preis",
        "regal_nr": "Regal",
    }
)
st.dataframe(
    display_data,
    hide_index=True,
    width="stretch",
    column_config={
        "Preis": st.column_config.NumberColumn(format="%.2f €"),
        "Lagerwert": st.column_config.NumberColumn(format="%.2f €"),
    },
)

if filtered.empty:
    st.caption("Keine Artikel entsprechen den ausgewählten Filtern.")
else:
    category_stock = (
        filtered.groupby("kategorie", as_index=False)["bestand"]
        .sum()
        .rename(columns={"kategorie": "Kategorie", "bestand": "Bestand"})
    )
    st.subheader("Bestand nach Kategorie")
    st.bar_chart(category_stock, x="Kategorie", y="Bestand")
