# Geometric Brownian Motion (GBM) Implementation

## Mathematical Formulation
We simulate stock prices using the Stochastic Differential Equation (SDE):
$$dS = \mu S dt + \sigma S dW$$

Where:
* **$S$**: Current Price
* **$\mu$ (Drift)**: Expected return (randomized per symbol between -0.05 and +0.05).
* **$\sigma$ (Volatility)**: Standard deviation of returns (randomized 0.01 to 0.06).
* **$dt$**: Time step (1 millisecond).
* **$dW$**: Wiener process (Brownian motion).

## Implementation Details
1.  **Box-Muller Transform:**
    We generate standard normal random variables ($Z$) for the Wiener process component using uniform random numbers $U_1, U_2$:
    $$Z = \sqrt{-2 \ln U_1} \cos(2\pi U_2)$$
    
2.  **Price Update:**
    The discrete update step in code is:
    `price += (drift * price * dt) + (volatility * price * Z * sqrt(dt))`

3.  **Realism:**
    * **Spread:** Bid/Ask spread is calculated as 0.05% - 0.2% of the price to mimic liquidity.
    * [cite_start]**Trade vs Quote:** We generate 70% Quote updates and 30% Trade executions to simulate realistic market noise[cite: 69].