/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "edgetx.h"
#if defined(RADIO_SAOLALINKV1)
#include "telemetry/crossfire.h"
#endif

#define STATUS_BAR_Y     (7*FH+1)

uint8_t selectedTelemView = 0;

#define BAR_LEFT    25
#define BAR_WIDTH   100

void displayRssiLine()
{
  if (TELEMETRY_STREAMING()) {
    lcdDrawSolidHorizontalLine(0, 55, 128, 0); // separator
    rxStatStruct *rxStat = getRxStatLabels();
    uint8_t rssi = min(rxStat->max, TELEMETRY_RSSI());
    lcdDrawNumber(LCD_W/2 -2, STATUS_BAR_Y, rssi, LEADING0 | RIGHT | SMLSIZE, 2);
    lcdDrawText(lcdLastLeftPos, STATUS_BAR_Y, ": ", RIGHT | SMLSIZE);
    lcdDrawText(lcdLastLeftPos, STATUS_BAR_Y, rxStat->label, RIGHT | SMLSIZE);
    lcdDrawRect(65, 57, 38, 7);
    uint8_t v = 4*rssi/11;
    lcdDrawFilledRect(66+36-v, 58, v, 5, (rssi < g_model.rfAlarms.warning) ? DOTTED : SOLID);
  }
  else {
    lcdDrawText(LCD_W/2, STATUS_BAR_Y, STR_NODATA, BLINK|CENTERED);
    lcdInvertLastLine();
  }
}

uint8_t barCoord(int16_t value, int16_t min, int16_t max)
{
  if (value <= min)
    return 0;
  else if (value >= max)
    return BAR_WIDTH-1;
  else
    return ((int32_t)(BAR_WIDTH-1) * (value - min)) / (max - min);
}

bool displayGaugesTelemetryScreen(TelemetryScreenData & screen)
{
  // Custom Screen with gauges
  uint8_t barHeight = 5;
  for (int8_t i=3; i>=0; i--) {
    FrSkyBarData & bar = screen.bars[i];
    source_t source = bar.source;
    getvalue_t barMin = bar.barMin;
    getvalue_t barMax = bar.barMax;
    if (source <= MIXSRC_LAST_CH) {
      barMin = calc100toRESX(barMin);
      barMax = calc100toRESX(barMax);
    }
    if (source) {
      uint8_t y = barHeight+6+i*(barHeight+6);
      drawSource(0, y+barHeight/2-3, source, SMLSIZE);
      lcdDrawRect(BAR_LEFT, y, BAR_WIDTH+1, barHeight+2);
      getvalue_t value = getValue(source);
      uint8_t thresholdX = 0;
      uint8_t width = (barMin < barMax) ? barCoord(value, barMin, barMax) : 99 - barCoord(value, barMax, barMin);
      uint8_t barShade = SOLID;
      lcdDrawFilledRect(BAR_LEFT+1, y+1, width, barHeight, barShade);
      for (uint8_t j=24; j<99; j+=25) {
        if (j>thresholdX || j>width) {
          lcdDrawSolidVerticalLine(j*BAR_WIDTH/100+BAR_LEFT+1, y+1, barHeight);
        }
      }
      if (thresholdX) {
        lcdDrawVerticalLine(BAR_LEFT+1+thresholdX, y-2, barHeight+3, DOTTED);
        lcdDrawSolidHorizontalLine(BAR_LEFT+thresholdX, y-2, 3);
      }
    }
    else {
      barHeight += 2;
    }
  }
  displayRssiLine();
  return barHeight < 13;
}

bool displayNumbersTelemetryScreen(TelemetryScreenData & screen)
{
  // Custom Screen with numbers
  uint8_t fields_count = 0;
  lcdDrawSolidVerticalLine(63, 8, 48);
  for (uint8_t i=0; i<4; i++) {
    for (uint8_t j=0; j<NUM_LINE_ITEMS; j++) {
      source_t field = screen.lines[i].sources[j];
      if (field > 0) {
        fields_count++;
      }
      if (i==3) {
        if (!TELEMETRY_STREAMING() || (screen.lines[i].sources[0] == 0 && screen.lines[i].sources[1] == 0)) {
          displayRssiLine();
          return fields_count;
        }
      }
      if (field) {
        LcdFlags att = (i==3 ? RIGHT|NO_UNIT : RIGHT|MIDSIZE|NO_UNIT);
        coord_t pos[] = {0, 65, 130};
        if (field >= MIXSRC_FIRST_TIMER && field <= MIXSRC_LAST_TIMER && i != 3) {
          // there is not enough space on LCD for displaying "Tmr1" or "Tmr2" and still see the - sign, we write "T1" or "T2" instead
          drawStringWithIndex(pos[j], 1+FH+2*FH*i, "T", field-MIXSRC_FIRST_TIMER+1, 0);
          drawTimerWithMode(pos[j+1] + 2, 1+FH+2*FH*i, field - MIXSRC_FIRST_TIMER, RIGHT | DBLSIZE);
          continue;
        }
        if (field >= MIXSRC_FIRST_GVAR && field <= MIXSRC_LAST_GVAR) {
          if (g_model.gvars[field - MIXSRC_FIRST_GVAR].name[0])
            lcdDrawSizedText(pos[j], 1+FH+2*FH*i,g_model.gvars[field - MIXSRC_FIRST_GVAR].name, LEN_GVAR_NAME, 0);
          else
            drawSource(pos[j], 1+FH+2*FH*i, field, 0);
        }
        else if (field >= MIXSRC_FIRST_TELEM && isGPSSensor(1+(field-MIXSRC_FIRST_TELEM)/3) && telemetryItems[(field-MIXSRC_FIRST_TELEM)/3].isAvailable()) {
          // we don't display GPS name, no space for it
          att = RIGHT|DBLSIZE|NO_UNIT;  //DBLSIZE ensure the telem screen specific display for GPS is used
        }
        else {
          drawSource(pos[j], 1+FH+2*FH*i, field, 0);
        }

        if (field >= MIXSRC_FIRST_TELEM) {
          TelemetryItem & telemetryItem = telemetryItems[(field-MIXSRC_FIRST_TELEM)/3]; // TODO macro to convert a source to a telemetry index
          if (!telemetryItem.isAvailable()) {
            continue;
          }
          else if (telemetryItem.isOld()) {
            att |= INVERS|BLINK;
          }
        }

        if (isSensorUnit(1+(field-MIXSRC_FIRST_TELEM)/3, UNIT_DATETIME) && field >= MIXSRC_FIRST_TELEM) {
          drawTelemScreenDate(pos[j+1]-36, 6+FH+2*FH*i, field, SMLSIZE|NO_UNIT);
        }
        else {
          drawSourceValue(pos[j+1]-2, (i==3 ? 1+FH+2*FH*i:FH+2*FH*i), field, att);
        }
      }
    }
  }
  lcdInvertLastLine();
  return fields_count;
}

bool displayCustomTelemetryScreen(uint8_t index)
{
  TelemetryScreenData & screen = g_model.screens[index];

  if (IS_BARS_SCREEN(selectedTelemView)) {
    return displayGaugesTelemetryScreen(screen);
  }

  displayNumbersTelemetryScreen(screen);

  return true;
}

bool displayTelemetryScreen()
{
#if defined(LUA)
  if (TELEMETRY_SCREEN_TYPE(selectedTelemView) == TELEMETRY_SCREEN_TYPE_SCRIPT) {
    return isTelemetryScriptAvailable(); // contents will be drawn by Lua Task
  }
#endif

  if (TELEMETRY_SCREEN_TYPE(selectedTelemView) == TELEMETRY_SCREEN_TYPE_NONE) {
    return false;
  }

  drawTelemetryTopBar();

  if (selectedTelemView < MAX_TELEMETRY_SCREENS) {
    return displayCustomTelemetryScreen(selectedTelemView);
  }

  return true;
}

#if defined(RADIO_SAOLALINKV1)
static int8_t findTyvorCrsfSensor(uint8_t id, uint8_t instance)
{
  for (uint8_t i = 0; i < MAX_TELEMETRY_SENSORS; ++i) {
    const auto &s = g_model.telemetrySensors[i];
    if (s.isAvailable() && s.type == TELEM_TYPE_CUSTOM && !s.subId &&
        s.id == id && s.instance == instance) {
      return i;
    }
  }
  return -1;
}

static void drawTyvorFpvField(coord_t xLabel, coord_t xVal, coord_t y,
                              const char *label, int8_t idx)
{
  lcdDrawText(xLabel, y, label, SMLSIZE);
  if (idx >= 0 && TELEMETRY_STREAMING() && telemetryItems[idx].isAvailable()) {
    LcdFlags att = RIGHT | SMLSIZE;
    if (telemetryItems[idx].isOld()) {
      att |= INVERS | BLINK;
    }
    drawSourceValue(xVal, y, MIXSRC_FIRST_TELEM + 3 * idx, att);
  } else {
    lcdDrawText(xVal, y, "--", RIGHT | SMLSIZE);
  }
}

void displayTyvorFpvTelemetryScreen()
{
  drawTelemetryTopBar();
  lcdDrawSolidVerticalLine(63, 8, 47);

  int8_t idxBat = findTyvorCrsfSensor(BATTERY_ID, 0);
  int8_t idxCur = findTyvorCrsfSensor(BATTERY_ID, 1);
  int8_t idxCap = findTyvorCrsfSensor(BATTERY_ID, 2);
  if (idxCap < 0) idxCap = findTyvorCrsfSensor(BATTERY_ID, 3);
  int8_t idxAlt = findTyvorCrsfSensor(BARO_ALT_ID, 0);
  if (idxAlt < 0) idxAlt = findTyvorCrsfSensor(GPS_ID, 4);
  int8_t idxSat = findTyvorCrsfSensor(GPS_ID, 5);

  int8_t idxLq  = findTyvorCrsfSensor(LINK_ID, 2);
  int8_t idxRss = findTyvorCrsfSensor(LINK_ID, 0);
  int8_t idxPwr = findTyvorCrsfSensor(LINK_ID, 6);
  if (idxPwr < 0) idxPwr = findTyvorCrsfSensor(LINK_TX_ID, 1);
  int8_t idxSpd = findTyvorCrsfSensor(GPS_ID, 2);
  int8_t idxFm  = findTyvorCrsfSensor(FLIGHT_MODE_ID, 0);

  // Left column: Drone power & nav | Right column: RF link & flight mode
  drawTyvorFpvField(1,  61, 10, "BAT", idxBat);
  drawTyvorFpvField(66, 127, 10, "LQ",  idxLq);

  drawTyvorFpvField(1,  61, 19, "CUR", idxCur);
  drawTyvorFpvField(66, 127, 19, "RSS", idxRss);

  drawTyvorFpvField(1,  61, 28, "CAP", idxCap);
  drawTyvorFpvField(66, 127, 28, "PWR", idxPwr);

  drawTyvorFpvField(1,  61, 37, "ALT", idxAlt);
  drawTyvorFpvField(66, 127, 37, "SPD", idxSpd);

  drawTyvorFpvField(1,  61, 46, "SAT", idxSat);
  drawTyvorFpvField(66, 127, 46, "FM",  idxFm);

  displayRssiLine();
}
#endif
