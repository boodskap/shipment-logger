"""Shipment logger board for its own case. x and y are the case's own (as in tub.part.txt)."""
from boardkit import Board, run
b = Board("shipment_logger", "Shipment logger board",
          outline=[(-1.4, -18.4, .6), (33.9, -18.4, .6), (33.9, 18.4, .6), (-1.4, 18.4, .6)],
          holes=[(2.0, -15.0, 2.2), (2.0, 15.0, 2.2), (2.0, -2.3, 2.2)],
          texts=[("SHIPMENT", 0.6, 7.2, {"rot": 90, "size": 0.8}), ("LOGGER", 2.0, 7.2, {"rot": 90, "size": 0.8})]
                + [(t, 4.6, y, {"rot": 90, "size": 0.8}) for t, y in (("VIN", -8.6), ("GND", -6.1), ("SCL", -3.6), ("SDA", -1.1))],
          notes=["U3 feels shocks up to 200 g. It sits between two screws, so that the board moves with the case.",
                 "J2 takes the temperature sensor board, which has its own small chip and hangs in the vented end of the case.",
                 "Pins as in shipment_logger.ino: D0 is the shock sensor's INT1, D6 clock and D7 data of both sensors."])
b.solid = ("U3", "R4")
b.core(xiao=(22.5, 9.3), wio=(22.5, -9.3), rot=-90, d0="SHOCK_INT", d6="SCL", d7="SDA")
b.battery(plug=(6.4, 5.4), plug_rot=90, fet=(22.0, -9.3), res=(22.0, -5.6))
b.radio_caps(c10u=(28.5, -5.6), c100n=(28.5, -9.3), rot10=90, rot100=90)
S = "Shock sensor"
b.add("U3", "Sensor_Motion:ADXL343", "Package_LGA:LGA-14_3x5mm_P0.8mm_LayoutBorder1x6y", "ADXL375",
      {1: "+3V3", 2: "GND", 3: None, 4: "GND", 5: "GND", 6: "+3V3", 7: "+3V3", 8: "SHOCK_INT", 9: None, 10: None, 11: None, 12: "SHOCK_ADDR", 13: "SDA", 14: "SCL"},
      (2.3, -8.65), 0, "ADXL375BCCZ", "Shock sensor, 200 g in 3 directions, LGA-14", S)
b.cap("C3", "100nF", {1: "+3V3", 2: "GND"}, (-0.35, -8.45), 90, "0603", "X7R 16 V", S)
b.cap("C4", "10uF", {1: "+3V3", 2: "GND"}, (1.9, 1.3), 0, "0805", "X5R 10 V", S)
b.res("R4", "10k", {1: "SHOCK_ADDR", 2: "GND"}, (-0.35, -11.5), 90, "0603", S)
T = "Temperature sensor and the two wires both sensors share"
b.jst("J2", "XH", 4, "SENSOR", {1: "+3V3", 2: "GND", 3: "SCL", 4: "SDA"}, (7.9, -8.6), 90, None, T)
b.res("R2", "4.7k", {1: "SCL", 2: "+3V3"}, (5.6, 13.4), 90, "0805", T)
b.res("R3", "4.7k", {1: "SDA", 2: "+3V3"}, (8.2, 13.4), 90, "0805", T)
run(b)
