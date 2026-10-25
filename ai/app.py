"""API - تشغيل: uvicorn app:app --host 0.0.0.0 --port 8000
التوثيق التفاعلي: http://localhost:8000/docs"""
from typing import List, Literal
from fastapi import FastAPI
from pydantic import BaseModel, Field
from fastapi.middleware.cors import CORSMiddleware
import predictor

app = FastAPI(title="SABQ Risk API - سَبْق")
app.add_middleware(CORSMiddleware, allow_origins=["*"], allow_methods=["*"], allow_headers=["*"])

class ZoneInput(BaseModel):
    zone_id: str = Field(..., examples=["Z-2-3"])
    hour: int = Field(..., ge=0, le=23)
    temperature: float
    humidity: float = Field(..., ge=0, le=100)
    vibration: float = Field(..., ge=0, le=10)
    wind_speed: float = Field(..., ge=0)
    work_type: Literal["ground", "height", "excavation", "electrical", "heavy_machinery", "concrete"]
    workers_count: int = Field(..., ge=0)
    shift_hours: float = Field(..., ge=0)
    recent_incidents: int = Field(0, ge=0)

@app.get("/health")
def health(): return {"status": "ok"}

@app.post("/predict")
def predict(z: ZoneInput): return predictor.predict(z.model_dump())

@app.post("/heatmap")
def heatmap(zones: List[ZoneInput]): return predictor.heatmap([z.model_dump() for z in zones])
