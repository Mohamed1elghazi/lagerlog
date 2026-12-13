import configparser
import os
from pathlib import Path

import mysql.connector
import pandas as pd
import streamlit as st


st.set_page_config(
    page_title="Produktionslager Dashboard",
    page_icon="📦",
    layout="wide",
)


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


def connect_database(settings):
    return mysql.connector.connect(
        host=settings["host"],
        port=settings["port"],
        database=settings["database"],
        user=settings["user"],
        password=settings["password"],
        connection_timeout=5,
        charset="utf8mb4",
    )


@st.cache_data(ttl=30)
def load_articles(host, port, database, user, password):
    settings = {
        "host": host,
        "port": port,
        "database": database,
        "user": user,
        "password": password,
    }
    connection = connect_database(settings)
    try:
        with connection.cursor(dictionary=True) as cursor:
            cursor.execute("SHOW COLUMNS FROM artikel")
            columns = {row["Field"] for row in cursor.fetchall()}
            location_column = (
                "regal_nr" if "regal_nr" in columns else "NULL AS regal_nr"
            )
            supplier_column = (
                "l.name AS lieferant"
                if "lieferant_id" in columns
                else "NULL AS lieferant"
            )
            supplier_join = (
                "LEFT JOIN lieferanten l ON a.lieferant_id = l.lieferant_id"
                if "lieferant_id" in columns
                else ""
            )
            cursor.execute(
                f"""
                SELECT a.artikel_id, a.artikelnummer, a.bezeichnung, a.kategorie,
                       a.bestand, a.mindestbestand, a.preis, {location_column},
                       {supplier_column}
                FROM artikel a
                {supplier_join}
                ORDER BY a.bezeichnung
                """
            )
            return cursor.fetchall()
    finally:
        connection.close()


@st.cache_data(ttl=30)
def load_transactions(host, port, database, user, password):
    settings = {
        "host": host,
        "port": port,
        "database": database,
        "user": user,
        "password": password,
    }
    connection = connect_database(settings)
    try:
        with connection.cursor(dictionary=True) as cursor:
            cursor.execute(
                """
                SELECT t.transaktion_id, t.typ, t.artikel_id, t.personal_nr,
                       t.menge, t.betrag, t.datum, a.bezeichnung, a.artikelnummer
                FROM transaktionen t
                LEFT JOIN artikel a ON a.artikel_id = t.artikel_id
                ORDER BY t.datum DESC
                LIMIT 5000
                """
            )
            return cursor.fetchall()
    finally:
        connection.close()


def format_euro(value):
    return f"{value:,.2f} €".replace(",", "X").replace(".", ",").replace("X", ".")


def stock_status(row):
    if row["bestand"] <= 0:
        return "Leer"
    if row["bestand"] < row["mindestbestand"]:
        return "Kritisch"
    if row["bestand"] == row["mindestbestand"]:
        return "Mindestbestand"
    return "Ausreichend"


def apply_article_filters(data):
    with st.sidebar:
        st.header("Artikelfilter")
        category_options = ["Alle Kategorien"] + sorted(
            data["kategorie"].dropna().unique().tolist()
        )
        selected_category = st.selectbox("Kategorie", category_options)
        status_options = ["Alle Bestände", "Leer", "Kritisch", "Mindestbestand", "Ausreichend"]
        selected_status = st.selectbox("Bestandsstatus", status_options)
        search = st.text_input(
            "Suche", placeholder="Artikelnummer, Name oder Regal"
        )

    filtered = data.copy()
    if selected_category != "Alle Kategorien":
        filtered = filtered[filtered["kategorie"] == selected_category]
    if selected_status != "Alle Bestände":
        filtered = filtered[filtered["Status"] == selected_status]
    if search:
        search_text = search.casefold()
        search_columns = [
            filtered["artikelnummer"].fillna("").astype(str),
            filtered["bezeichnung"].fillna("").astype(str),
            filtered["regal_nr"].fillna("").astype(str),
        ]
        search_mask = pd.concat(search_columns, axis=1).apply(
            lambda row: any(search_text in value.casefold() for value in row),
            axis=1,
        )
        filtered = filtered[search_mask]
    return filtered


def render_stock_table(data):
    display_data = data[
        [
            "artikelnummer",
            "bezeichnung",
            "kategorie",
            "bestand",
            "mindestbestand",
            "Status",
            "preis",
            "Lagerwert",
            "regal_nr",
            "lieferant",
        ]
    ].rename(
        columns={
            "artikelnummer": "Artikelnummer",
            "bezeichnung": "Bezeichnung",
            "kategorie": "Kategorie",
            "bestand": "Bestand",
            "mindestbestand": "Mindestbestand",
            "preis": "Preis",
            "Lagerwert": "Lagerwert",
            "regal_nr": "Regal",
            "lieferant": "Lieferant",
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
    if data.empty:
        st.caption("Keine Artikel entsprechen den ausgewählten Filtern.")
        return

    csv = display_data.to_csv(index=False, sep=";", decimal=",").encode("utf-8-sig")
    st.download_button(
        "Gefilterte Artikelliste herunterladen",
        data=csv,
        file_name="lagerbestand.csv",
        mime="text/csv",
        width="stretch",
    )


st.title("📦 Produktionslager Dashboard")
st.caption(
    "Aktuelle Bestände, Lagerwerte und Lagerbewegungen aus der "
    "Produktionslager-Datenbank."
)

with st.sidebar:
    st.header("Daten")
    if st.button("Daten aktualisieren", width="stretch"):
        st.cache_data.clear()
        st.rerun()
    st.caption("Die Daten werden automatisch alle 30 Sekunden aktualisiert.")
    with st.expander("So funktioniert das Dashboard"):
        st.markdown(
            "- **Kritisch:** Bestand liegt unter dem Mindestbestand.\n"
            "- **Leer:** Bestand ist 0 oder negativ.\n"
            "- **Lagerwert:** Bestand × Artikelpreis.\n"
            "- Bewegungen zeigen die letzten 5.000 Buchungen."
        )

try:
    database_settings = read_database_settings()
    articles = load_articles(**database_settings)
    transactions = load_transactions(**database_settings)
except (OSError, configparser.Error, ValueError) as error:
    st.error(f"Datenbankkonfiguration konnte nicht gelesen werden: {error}")
    st.info("Lege eine config.ini anhand der config.example.ini an oder setze DB_USER.")
    st.stop()
except mysql.connector.Error as error:
    st.error(
        "Die Datenbank ist nicht erreichbar oder die Abfrage ist fehlgeschlagen: "
        f"{error}"
    )
    st.info(
        "Prüfe die Verbindung und verwende einen Datenbankbenutzer mit "
        "SELECT-Rechten auf artikel, transaktionen und lieferanten."
    )
    st.stop()

article_columns = [
    "artikel_id",
    "artikelnummer",
    "bezeichnung",
    "kategorie",
    "bestand",
    "mindestbestand",
    "preis",
    "regal_nr",
    "lieferant",
]
article_data = pd.DataFrame(articles, columns=article_columns)
if article_data.empty:
    st.info("Die Artikeltabelle enthält noch keine Einträge.")
    st.stop()

article_data["kategorie"] = article_data["kategorie"].fillna("Ohne Kategorie").astype(str)
article_data["bestand"] = pd.to_numeric(article_data["bestand"], errors="coerce").fillna(0)
article_data["mindestbestand"] = pd.to_numeric(
    article_data["mindestbestand"], errors="coerce"
).fillna(0)
article_data["preis"] = pd.to_numeric(article_data["preis"], errors="coerce").fillna(0)
article_data["Lagerwert"] = article_data["bestand"] * article_data["preis"]
article_data["Status"] = article_data.apply(stock_status, axis=1)

transaction_data = pd.DataFrame(
    transactions,
    columns=[
        "transaktion_id",
        "typ",
        "artikel_id",
        "personal_nr",
        "menge",
        "betrag",
        "datum",
        "bezeichnung",
        "artikelnummer",
    ],
)
if not transaction_data.empty:
    transaction_data["datum"] = pd.to_datetime(
        transaction_data["datum"], errors="coerce"
    )
    transaction_data["menge"] = pd.to_numeric(
        transaction_data["menge"], errors="coerce"
    ).fillna(0)
    transaction_data["betrag"] = pd.to_numeric(
        transaction_data["betrag"], errors="coerce"
    ).fillna(0)

filtered_articles = apply_article_filters(article_data)
low_stock = article_data[article_data["Status"].isin(["Leer", "Kritisch"])]

overview_tab, stock_tab, movement_tab = st.tabs(
    ["Übersicht", "Bestandsanalyse", "Lagerbewegungen"]
)

with overview_tab:
    metric_columns = st.columns(4)
    metric_columns[0].metric(
        "Artikel", f"{len(article_data):,}".replace(",", ".")
    )
    metric_columns[1].metric(
        "Kritischer Bestand", f"{len(low_stock):,}".replace(",", ".")
    )
    metric_columns[2].metric(
        "Lagerbestand",
        f"{int(article_data['bestand'].sum()):,}".replace(",", "."),
    )
    metric_columns[3].metric(
        "Lagerwert", format_euro(float(article_data["Lagerwert"].sum()))
    )

    if not low_stock.empty:
        st.warning(
            f"{len(low_stock)} Artikel sind leer oder unter dem Mindestbestand."
        )
        with st.expander("Priorisierte Bestandswarnungen", expanded=True):
            warning_data = low_stock[
                [
                    "artikelnummer",
                    "bezeichnung",
                    "bestand",
                    "mindestbestand",
                    "Status",
                    "regal_nr",
                ]
            ].sort_values(["Status", "bestand"], ascending=[True, True])
            warning_data = warning_data.rename(
                columns={
                    "artikelnummer": "Artikelnummer",
                    "bezeichnung": "Bezeichnung",
                    "bestand": "Bestand",
                    "mindestbestand": "Mindestbestand",
                    "regal_nr": "Regal",
                }
            )
            st.dataframe(warning_data, hide_index=True, width="stretch")

    category_stock = (
        article_data.groupby("kategorie", as_index=False)["bestand"]
        .sum()
        .sort_values("bestand", ascending=False)
        .rename(columns={"kategorie": "Kategorie", "bestand": "Bestand"})
    )
    st.subheader("Bestand nach Kategorie")
    st.bar_chart(category_stock, x="Kategorie", y="Bestand")

with stock_tab:
    st.subheader(f"Artikel ({len(filtered_articles)} Treffer)")
    render_stock_table(filtered_articles)

    if not filtered_articles.empty:
        stock_chart = (
            filtered_articles.groupby("kategorie", as_index=False)[
                ["bestand", "mindestbestand"]
            ]
            .sum()
            .rename(
                columns={
                    "kategorie": "Kategorie",
                    "bestand": "Bestand",
                    "mindestbestand": "Mindestbestand",
                }
            )
        )
        st.subheader("Bestand im Vergleich zum Mindestbestand")
        st.bar_chart(stock_chart, x="Kategorie", y=["Bestand", "Mindestbestand"])

with movement_tab:
    st.subheader("Lagerbewegungen")
    if transaction_data.empty:
        st.info("Für Lagerbewegungen sind noch keine Transaktionen vorhanden.")
    else:
        minimum_date = transaction_data["datum"].min()
        maximum_date = transaction_data["datum"].max()
        if pd.isna(minimum_date) or pd.isna(maximum_date):
            st.warning("Die Datumswerte der Transaktionen sind ungültig.")
        else:
            with st.sidebar:
                st.header("Bewegungsfilter")
                selected_types = st.multiselect(
                    "Transaktionstyp",
                    sorted(transaction_data["typ"].dropna().unique().tolist()),
                    default=[],
                )
                date_range = st.date_input(
                    "Zeitraum",
                    value=(minimum_date.date(), maximum_date.date()),
                    min_value=minimum_date.date(),
                    max_value=maximum_date.date(),
                )

            filtered_transactions = transaction_data.copy()
            if selected_types:
                filtered_transactions = filtered_transactions[
                    filtered_transactions["typ"].isin(selected_types)
                ]
            if isinstance(date_range, tuple) and len(date_range) == 2:
                start_date, end_date = date_range
                filtered_transactions = filtered_transactions[
                    (filtered_transactions["datum"].dt.date >= start_date)
                    & (filtered_transactions["datum"].dt.date <= end_date)
                ]

            movement_columns = st.columns(3)
            movement_columns[0].metric(
                "Transaktionen",
                f"{len(filtered_transactions):,}".replace(",", "."),
            )
            movement_columns[1].metric(
                "Menge gesamt",
                f"{int(filtered_transactions['menge'].sum()):,}".replace(",", "."),
            )
            movement_columns[2].metric(
                "Betrag gesamt",
                format_euro(float(filtered_transactions["betrag"].sum())),
            )

            daily_movements = (
                filtered_transactions.groupby(
                    filtered_transactions["datum"].dt.date, as_index=False
                )
                .agg(Menge=("menge", "sum"), Transaktionen=("transaktion_id", "count"))
                .rename(columns={"datum": "Datum"})
            )
            if not daily_movements.empty:
                st.subheader("Tagesverlauf")
                st.line_chart(daily_movements, x="Datum", y="Menge")

            transaction_display = filtered_transactions[
                [
                    "datum",
                    "typ",
                    "artikelnummer",
                    "bezeichnung",
                    "menge",
                    "betrag",
                    "personal_nr",
                ]
            ].rename(
                columns={
                    "datum": "Datum",
                    "typ": "Typ",
                    "artikelnummer": "Artikelnummer",
                    "bezeichnung": "Bezeichnung",
                    "menge": "Menge",
                    "betrag": "Betrag",
                    "personal_nr": "Personalnummer",
                }
            )
            st.dataframe(
                transaction_display,
                hide_index=True,
                width="stretch",
                column_config={
                    "Datum": st.column_config.DatetimeColumn(format="DD.MM.YYYY HH:mm"),
                    "Betrag": st.column_config.NumberColumn(format="%.2f €"),
                },
            )
            if filtered_transactions.empty:
                st.caption("Keine Transaktionen entsprechen den ausgewählten Filtern.")
