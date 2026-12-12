from pathlib import Path
source=Path(__file__).with_name('VerifyDragonFlightPIE.py')
exec(compile(source.read_text(encoding='utf-8').replace('unreal._dragon_flight_check=FlightCheck()','unreal._dragon_flight_check=FlightCheck(True)'),str(source),'exec'))
