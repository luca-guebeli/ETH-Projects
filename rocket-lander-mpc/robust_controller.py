from __future__ import annotations

import numpy as np

from coco_rocket_lander.algs import Controller


class GuidedPDController(Controller):
    
    def compute_action(self, state, env):
        x, y, vx, vy, theta, omega, left_contact, right_contact = state
        x_ref, y_ref, theta_ref = env.get_landing_position()

        if left_contact and right_contact:
            return np.zeros(3)

        mass, _ = env.get_mass_properties()
        gravity = -env.cfg.gravity

        dx = x - x_ref
        dy = y - y_ref

        # High above the pad, aim for a moderate velocity toward the center
        # Close to the pad, remove drift aggressively.
        vx_des = np.clip(-0.45 * dx, -1.8, 1.8)
        if dy < 4.0:
            vx_des = np.clip(-0.75 * dx, -0.9, 0.9)
        ax_cmd = np.clip(1.0 * (vx_des - vx), -3.2, 3.2)

        # Vertical guidance: descend quickly at altitude, then brake into a gentle touchdown
        sink_rate = np.clip(0.32 * dy + 0.35, 0.35, 2.6)
        if dy < 2.5:
            sink_rate = np.clip(0.22 * dy + 0.18, 0.18, 0.75)
        vy_des = -sink_rate
        ay_cmd = np.clip(1.8 * (vy_des - vy), -5.5, 8.0)
        fe = mass * (gravity + ay_cmd) / env.cfg.main_engine_thrust

        # Attitude reference: lean slightly into the desired acceleration, but
        # keep the rocket close to vertical near the landing platform.
        theta_des = np.clip(-0.025 * ax_cmd, -0.10, 0.10)
        if dy < 3.0:
            theta_des *= 0.4

        theta_error = theta - theta_des

        # Side thrusters provide lateral force and also help damp attitude.
        fs_translation = mass * ax_cmd / env.cfg.side_engine_thrust
        fs_translation = np.clip(fs_translation, -0.55, 0.55)
        fs_attitude = 6.0 * theta_error + 3.2 * omega

        if abs(theta_error) > 0.12 or abs(omega) > 0.35:
            fs_translation *= 0.2

        fs = fs_translation + fs_attitude

        # Nozzle vectoring is reserved mainly for attitude damping. 
        # Positive nozzle angle produces negative angular acceleration.
        phi = 3.2 * theta_error + 1.8 * omega

        return np.array(
            [
                np.clip(fe, 0.0, 1.0),
                np.clip(fs, -1.0, 1.0),
                np.clip(phi, -1.0, 1.0),
            ],
            dtype=float,
        )
