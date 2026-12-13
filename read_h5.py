
import h5py
import json
import os
import numpy as np

file_path = r"C:\satnog_data\Data_Structure_Project\95788349-52e7-4b54-9c05-60d8722b9ca1.h5"

with h5py.File(file_path, "r") as f:

    # 讀取 metadata
    metadata = json.loads(f.attrs["metadata"])

    # 從 TLE 取得衛星名稱
    tle = metadata["tle"]
    satellite_name = tle.splitlines()[0].replace("0 ", "", 1)

    # 讀取觀測 ID
    observation_id = metadata["observation_id"]

    # 讀取觀測開始時間
    start_time = f["waterfall"].attrs["start_time"]

    # 讀取相對時間
    relative_time = f["waterfall/relative_time"][:]

    print("Satellite:", satellite_name)
    print("Observation ID:", observation_id)
    print("Start time:", start_time)

    print("\nRelative time:")
    print("First value:", relative_time[0])
    print("Last value:", relative_time[-1])
    print("Minimum:", np.min(relative_time))
    print("Maximum:", np.max(relative_time))
    print("First 10 values:", relative_time[:10])

    print("\nHDF5 file path:")
    print(os.path.abspath(file_path))
