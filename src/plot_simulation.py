import sys
import webbrowser
from pathlib import Path

import pandas as pd
import plotly.graph_objects as go

#Load the CSV file
csv_path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("simulation_log.csv")

if not csv_path.exists():
    raise FileNotFoundError(f"Could not find {csv_path}")

df = pd.read_csv(csv_path)

if df.empty:
    raise ValueError("The simulation CSV contains no data.")

df = df.sort_values("Time").reset_index(drop=True)

#Graph Colors
BACKGROUND = "#111111"
CARD_BACKGROUND = "#1B1B1B"
GRID_COLOR = "#2A2A2A"
TEXT_COLOR = "#E8E8E8"
SECONDARY_TEXT = "#929292"

RABBIT_COLOR = "#3976C5"
FOX_COLOR = "#4B9B63"

MALE_COLOR = "#608FCE"
FEMALE_COLOR = "#CF83A3"
CHILD_COLOR = "#D8B46C"

#Create marker sizes without losing any recorded frames
marker_interval = max(1, len(df)//45)

marker_sizes = [
    5 if i % marker_interval == 0 or i == len(df)-1 else 0
    for i in range(len(df))
]

#Store all generated graphs
figures = []

#Create a graph
def create_graph(title, y_label, traces, height=380, integer_axis=False, y_range=None):

    fig = go.Figure()

    for label, values, color in traces:
        fig.add_trace(go.Scattergl(
            x=df["Time"],
            y=values,
            name=label,
            mode="lines+markers",
            line=dict(
                color=color,
                width=2
            ),
            marker=dict(
                size=marker_sizes,
                color=color
            ),
            connectgaps=False,
            hovertemplate="%{y:,.3f}<extra></extra>" if not integer_axis else "%{y:,.0f}<extra></extra>"
        ))

    fig.update_layout(
        title=dict(
            text=title,
            x=0.025,
            xanchor="left",
            font=dict(
                size=19,
                color=TEXT_COLOR
            )
        ),
        paper_bgcolor=CARD_BACKGROUND,
        plot_bgcolor=CARD_BACKGROUND,
        font=dict(
            family="Inter, Arial, sans-serif",
            size=13,
            color=TEXT_COLOR
        ),
        height=height,
        autosize=True,
        margin=dict(
            l=65,
            r=30,
            t=65,
            b=90
        ),
        hovermode="x unified",
        hoverlabel=dict(
            bgcolor="#303030",
            bordercolor="#414141",
            font=dict(
                family="Arial",
                size=13,
                color=TEXT_COLOR
            )
        ),
        legend=dict(
            orientation="h",
            x=0.5,
            xanchor="center",
            y=-0.22,
            yanchor="top",
            bgcolor="rgba(0,0,0,0)"
        ),
        modebar=dict(
            bgcolor="rgba(0,0,0,0)",
            color=SECONDARY_TEXT,
            activecolor=TEXT_COLOR
        ),
        dragmode="zoom"
    )

    #Style the horizontal axis
    fig.update_xaxes(
        title_text="Simulation time (s)",
        showgrid=False,
        zeroline=False,
        showline=False,
        tickfont=dict(color=SECONDARY_TEXT),
        hoverformat=".2f",
        showspikes=True,
        spikecolor="#626262",
        spikethickness=1,
        spikemode="across",
        spikesnap="cursor"
    )

    #Style the vertical axis
    fig.update_yaxes(
        title_text=y_label,
        showgrid=True,
        gridcolor=GRID_COLOR,
        gridwidth=1,
        zeroline=False,
        showline=False,
        tickfont=dict(color=SECONDARY_TEXT),
        rangemode="tozero"
    )

    if integer_axis:
        fig.update_yaxes(tickformat=",d")

    if y_range is not None:
        fig.update_yaxes(range=y_range)

    figures.append(fig)

    return fig


#Overall Population Dynamics
create_graph(
    "Population dynamics",
    "Population",
    [
        ("Rabbits", df["RabbitPopulation"], RABBIT_COLOR),
        ("Foxes", df["FoxPopulation"], FOX_COLOR)
    ],
    height=450,
    integer_axis=True
)


#Rabbit Population Composition
create_graph(
    "Rabbit population composition",
    "Population",
    [
        ("Males", df["RabbitMales"], MALE_COLOR),
        ("Females", df["RabbitFemales"], FEMALE_COLOR),
        ("Children", df["RabbitChildren"], CHILD_COLOR)
    ],
    integer_axis=True
)


#Fox Population Composition
create_graph(
    "Fox population composition",
    "Population",
    [
        ("Males", df["FoxMales"], MALE_COLOR),
        ("Females", df["FoxFemales"], FEMALE_COLOR),
        ("Children", df["FoxChildren"], CHILD_COLOR)
    ],
    integer_axis=True
)


#All Genetic Traits
genes = [
    ("Speed", "Average speed", "Speed"),
    ("Eyesight", "Average eyesight", "Eyesight radius"),
    ("Attractiveness", "Average attractiveness", "Attractiveness"),
    ("Gestation", "Average gestation period", "Gestation time (s)")
]

for gene, title, y_label in genes:

    #Do not plot gene averages when the species is extinct
    rabbit_values = df[f"RabbitAvg{gene}"].where(df["RabbitPopulation"] > 0)
    fox_values = df[f"FoxAvg{gene}"].where(df["FoxPopulation"] > 0)

    create_graph(
        title,
        y_label,
        [
            ("Rabbits", rabbit_values, RABBIT_COLOR),
            ("Foxes", fox_values, FOX_COLOR)
        ],
        y_range=[0, 10] if gene == "Attractiveness" else None
    )


#Plotly configuration
config = {
    "responsive": True,
    "displaylogo": False,
    "scrollZoom": True,
    "toImageButtonOptions": {
        "format": "png",
        "scale": 3
    },
    "modeBarButtonsToRemove": [
        "lasso2d",
        "select2d"
    ]
}


#Convert the graphs to HTML
graph_cards = []

for i, fig in enumerate(figures):

    graph_html = fig.to_html(
        full_html=False,
        include_plotlyjs=True if i == 0 else False,
        config=config
    )

    card_class = "chart-card wide" if i == 0 else "chart-card"

    graph_cards.append(
        f'<div class="{card_class}">{graph_html}</div>'
    )


#Create the dashboard
html = f"""
<!DOCTYPE html>
<html lang="en">

<head>

    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">

    <title>Life Simulation — Analytics</title>

    <style>

        * {{
            box-sizing: border-box;
        }}

        body {{
            margin: 0;
            background: {BACKGROUND};
            color: {TEXT_COLOR};
            font-family: Inter, Arial, sans-serif;
        }}

        .container {{
            width: min(1440px, 94%);
            margin: 48px auto;
        }}

        h1 {{
            font-size: 30px;
            font-weight: 600;
            letter-spacing: -1px;
            margin: 0 0 12px;
        }}

        .subtitle {{
            font-size: 14px;
            color: {SECONDARY_TEXT};
            margin-bottom: 32px;
        }}

        .dashboard {{
            display: grid;
            grid-template-columns: repeat(2, minmax(0, 1fr));
            gap: 20px;
        }}

        .chart-card {{
            min-width: 0;
            background: {CARD_BACKGROUND};
            border: 1px solid #303030;
            border-radius: 16px;
            overflow: hidden;
            padding: 8px;
        }}

        .wide {{
            grid-column: 1 / -1;
        }}

        @media (max-width: 900px) {{

            .dashboard {{
                grid-template-columns: 1fr;
            }}

            .container {{
                margin: 25px auto;
            }}

        }}

    </style>

</head>

<body>

    <main class="container">

        <h1>Life Simulation</h1>

        <div class="subtitle">
            Population dynamics and genetic evolution
            &nbsp;·&nbsp;
            {len(df):,} recorded frames
            &nbsp;·&nbsp;
            {df["Time"].iloc[-1]:.2f} seconds
        </div>

        <div class="dashboard">

            {"".join(graph_cards)}

        </div>

    </main>

</body>

</html>
"""

#Write and overwrite the dashboard file
output_path = csv_path.with_name("simulation_graphs.html")
output_path.write_text(html, encoding="utf-8")

print(f"Dashboard saved to: {output_path.resolve()}")

#Open the dashboard
webbrowser.open(output_path.resolve().as_uri())