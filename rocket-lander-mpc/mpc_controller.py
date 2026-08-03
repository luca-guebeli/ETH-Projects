from __future__ import annotations

import numpy as np

import cvxpy as cp

from coco_rocket_lander.algs import Controller
from coco_rocket_lander.env import SystemModel
from robust_controller import GuidedPDController


class MPCController(Controller):
    """
    The MPC uses the provided linearized model around upright hover. The first
    input is a deviation from hover thrust; the returned environment action is
    shifted back to absolute normalized thrust.
    """

    def __init__(self, horizon: int = 18, sample_time: float = 0.2):
        self.horizon = horizon
        self.sample_time = sample_time
        self.control_interval = max(1, int(round(sample_time * 60))) # How often the MPC is solved (with sample_time 0.2 -> every 12 frames)

        self._problem = None
        self._x0 = None
        self._xref = None
        self._u = None
        self._hover_thrust = None
        self._last_action = None
        self._counter = 0 # Used to count the frames
        self._fallback = GuidedPDController() # Fallback in case the MPC goes out of its boundaries

    def _build_problem(self, env):
        model = SystemModel(env)
        model.calculate_linear_system_matrices()
        model.discretize_system_matrices(self.sample_time)
        A, B = model.get_discrete_linear_system_matrices()

        mass, _ = env.get_mass_properties()
        self._hover_thrust = -env.cfg.gravity * mass / env.cfg.main_engine_thrust # Computes Main Engine thrust needed to hover

        # Number of control inputs and state variables
        nx = 6
        nu = 3
        N = self.horizon
        
        # Decision variables for the predicted states and inputs
        x = cp.Variable((nx, N + 1))
        u = cp.Variable((nu, N))
        
        # Parameters for the current state and reference
        x0 = cp.Parameter(nx)
        xref = cp.Parameter((nx, N + 1))

        # Quadratic cost weights (largest weight is on theta, because keeping the rocket upright is the priority)
        q = np.sqrt(np.array([2.0, 0.7, 1.5, 2.4, 35.0, 6.0]))
        q_terminal = np.sqrt(np.array([18.0, 12.0, 5.0, 8.0, 70.0, 14.0])) # Sets harsher constraints for the end 
        r = np.sqrt(np.array([0.35, 0.08, 0.12])) # Discourages aggressive thrust
        r_delta = np.sqrt(np.array([0.08, 0.06, 0.08])) # Discourages sudden changes

        constraints = [x[:, 0] == x0]
        cost = 0

        # Prevents the main thrust to cross the [0,1] boundaries
        main_min = -self._hover_thrust
        main_max = 1.0 - self._hover_thrust

        for k in range(N):
            constraints += [
                x[:, k + 1] == A @ x[:, k] + B @ u[:, k], # Predicted Dynamics
                u[0, k] >= main_min,
                u[0, k] <= main_max,
                u[1, k] >= -1.0,
                u[1, k] <= 1.0,
                u[2, k] >= -1.0,
                u[2, k] <= 1.0,
                x[2, k + 1] >= -8.0,
                x[2, k + 1] <= 8.0,
                x[3, k + 1] >= -6.0,
                x[3, k + 1] <= 3.0,
                x[4, k + 1] >= -0.55,
                x[4, k + 1] <= 0.55,
            ]
            # Predicted state - desired state
            state_error = x[:, k] - xref[:, k]
            # Apply quadratic cost
            cost += cp.sum_squares(cp.multiply(q, state_error))
            cost += cp.sum_squares(cp.multiply(r, u[:, k]))
            if k > 0:
                cost += cp.sum_squares(cp.multiply(r_delta, u[:, k] - u[:, k - 1]))

        # Adds the terminal error, rewards beeing steady
        terminal_error = x[:, N] - xref[:, N]
        cost += cp.sum_squares(cp.multiply(q_terminal, terminal_error))

        self._x0 = x0
        self._xref = xref
        self._u = u
        self._problem = cp.Problem(cp.Minimize(cost), constraints)

    def _reference_trajectory(self, current_state):
        dx, dy, vx, vy, theta, omega = current_state
        ref = np.zeros((6, self.horizon + 1))

        lateral_settle_time = np.clip(1.5 + 0.35 * abs(dx), 2.5, 6.0)
        sink_rate = np.clip(0.35 * dy + 0.45, 0.45, 2.8)
        if dy < 3.0: # Break near touchdown
            sink_rate = np.clip(0.22 * dy + 0.18, 0.18, 0.8)

        # Setting desired state variables
        for k in range(self.horizon + 1):
            t = k * self.sample_time

            lateral_fraction = max(0.0, 1.0 - t / lateral_settle_time)
            ref[0, k] = dx * lateral_fraction
            ref[2, k] = -dx / lateral_settle_time if lateral_fraction > 0 else 0.0

            y_remaining = max(0.0, dy - sink_rate * t)
            ref[1, k] = y_remaining
            ref[3, k] = -sink_rate if y_remaining > 0.25 else 0.0

            ref[4, k] = 0.0
            ref[5, k] = 0.0

        return ref
        
    # Solves the MPC using OSQP, and returns the 3 inputs
    def _solve_mpc_action(self, relative_state):
        self._x0.value = relative_state
        self._xref.value = self._reference_trajectory(relative_state)

        self._problem.solve(
            solver=cp.OSQP,
            warm_start=True,
            max_iter=4000,
            eps_abs=1e-3,
            eps_rel=1e-3,
            polish=False,
            verbose=False,
        )

        if self._problem.status not in (cp.OPTIMAL, cp.OPTIMAL_INACCURATE):
            return None
        
        first_input = np.asarray(self._u[:, 0].value, dtype=float).reshape(3)
        return np.array(
            [
                self._hover_thrust + first_input[0],
                first_input[1],
                first_input[2],
            ],
            dtype=float,
        )

    def compute_action(self, state, env):
        if self._problem is None:
            self._build_problem(env)

        x, y, vx, vy, theta, omega, left_contact, right_contact = state
        x_ref, y_ref, _ = env.get_landing_position()

        if left_contact and right_contact:
            self._last_action = np.zeros(3)
            return self._last_action

        relative_state = np.array(
            [x - x_ref, y - y_ref, vx, vy, theta, omega],
            dtype=float,
        )

        # The MPC model is linearized around an upright rocket
        # If the rocket leaves that region, use the stabilizing feedback controller
        
        if abs(theta) > 0.12 or abs(omega) > 0.35:
            self._last_action = self._fallback.compute_action(state, env)
            self._last_action = np.clip(
                self._last_action,
                [0.0, -1.0, -1.0],
                [1.0, 1.0, 1.0],
            )
            self._counter += 1
            return self._last_action.copy()

        should_resolve = (
            self._last_action is None
            or self._counter % self.control_interval == 0
        )

        if should_resolve:
            try:
                action = self._solve_mpc_action(relative_state)
            except Exception:
                action = None

            if action is None:
                action = self._fallback.compute_action(state, env)

            self._last_action = np.clip(action, [0.0, -1.0, -1.0], [1.0, 1.0, 1.0])

        self._counter += 1
        return self._last_action.copy()