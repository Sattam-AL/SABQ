"""SABQ Risk API - سبق
Run: python -m uvicorn app:app --host 0.0.0.0 --port 8000
Docs: http://localhost:8000/docs
"""

from typing import List, Literal

from fastapi import FastAPI, HTTPException
from pydantic import BaseModel, Field
from fastapi.middleware.cors import CORSMiddleware

import predictor


app = FastAPI(title="SABQ Risk API - سبق")

app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_methods=["*"],
    allow_headers=["*"]
)


# 1. Work types
WorkType = Literal[
    "ground",
    "height",
    "excavation",
    "electrical",
    "heavy_machinery",
    "concrete"
]


# 2. Full input for prediction
class ZoneInput(BaseModel):
    zone_id: str = Field(..., examples=["Z-2-3"])
    hour: int = Field(..., ge=0, le=23)
    temperature: float
    humidity: float = Field(..., ge=0, le=100)
    vibration: float = Field(..., ge=0, le=10)
    wind_speed: float = Field(..., ge=0)
    work_type: WorkType
    workers_count: int = Field(..., ge=0)
    shift_hours: float = Field(..., ge=0)
    recent_incidents: int = Field(0, ge=0)


# 3. Existing API endpoints
@app.get("/health")
def health():
    return {"status": "ok"}


@app.post("/predict")
def predict(z: ZoneInput):
    return predictor.predict(z.model_dump())


@app.post("/heatmap")
def heatmap(zones: List[ZoneInput]):
    return predictor.heatmap(
        [z.model_dump() for z in zones]
    )


# 4. Store engineer-entered zone information
zone_data = {}


class ZoneSetup(BaseModel):
    zone_id: str
    work_type: WorkType
    workers_count: int = Field(..., ge=0)
    shift_hours: float = Field(..., ge=0)
    recent_incidents: int = Field(0, ge=0)


# 5. Engineer configures a zone
@app.post("/zone")
def save_zone(z: ZoneSetup):
    zone_data[z.zone_id] = z.model_dump()

    return {
        "message": "Zone saved successfully",
        "zone_id": z.zone_id
    }


# 6. Station sensor readings
class StationReading(BaseModel):
    zone_id: str
    hour: int = Field(..., ge=0, le=23)
    temperature: float
    humidity: float = Field(..., ge=0, le=100)
    vibration: float = Field(..., ge=0, le=10)
    wind_speed: float = Field(..., ge=0)


# 7. Combine readings and predict risk
@app.post("/reading")
def receive_reading(r: StationReading):

    # Check whether engineer configured this zone
    if r.zone_id not in zone_data:
        raise HTTPException(
            status_code=404,
            detail="Zone not configured by engineer"
        )

    # Combine station readings with engineer data
    combined = {
        **zone_data[r.zone_id],
        **r.model_dump()
    }

    # Predict risk using existing AI model
    result = predictor.predict(combined)

    # Convert risk category to alarm level
    level_map = {
        "low": 0,
        "medium": 1,
        "high": 2
    }

    risk_level = result["risk_level"]
    level = level_map[risk_level]

    # Return alarm level to station
    return {
        "zone_id": r.zone_id,
        "level": level,
        "risk_level": risk_level,
        "risk_score": result["risk_score"]
    }
