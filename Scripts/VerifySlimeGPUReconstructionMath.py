"""Check reconstruction's CPU-column/HLSL-row Jacobi mapping without Unreal or numpy.

Run: python Scripts/VerifySlimeGPUReconstructionMath.py
Reads the rotation assignments from both sources and tests 503 deterministic
covariance matrices, including the historical opposite-sign regression.
This is offline source-arithmetic parity, not GPU execution or PIE acceptance.
"""
import argparse
import json
import math
import random
import re
from pathlib import Path


def identity():
    return [[float(row == column) for column in range(3)] for row in range(3)]


def multiply(left, right):
    return [[sum(left[row][k] * right[k][column] for k in range(3))
             for column in range(3)] for row in range(3)]


def transpose(matrix):
    return [list(row) for row in zip(*matrix)]


def rotation_sign(source, pattern, label):
    match = re.search(pattern, source)
    assert match, 'Rotation assignment changed; review the parity adapter: ' + label
    return -1. if match.group(1) == '-' else 1.


def kernel(covariance, signs, column_indexing):
    diagonal = [row[:] for row in covariance]
    vectors = identity()
    for _ in range(10):
        p, q, maximum = 0, 1, 0.
        for i in range(3):
            for k in range(i + 1, 3):
                value = abs(diagonal[k][i] if column_indexing else diagonal[i][k])
                if value >= maximum:
                    p, q, maximum = i, k, value
        if maximum < 1e-6:
            break
        apq = diagonal[q][p] if column_indexing else diagonal[p][q]
        tau = (diagonal[q][q] - diagonal[p][p]) / (2. * apq)
        sign = 1. if tau > 0. else -1. if tau < 0. else 0.
        tangent = sign / (abs(tau) + math.sqrt(1. + tau * tau))
        cosine = 1. / math.sqrt(1. + tangent * tangent)
        sine = tangent * cosine
        rotation = identity()
        rotation[p][p] = rotation[q][q] = cosine
        if column_indexing:
            rotation[q][p], rotation[p][q] = signs[0] * sine, signs[1] * sine
        else:
            rotation[p][q], rotation[q][p] = signs[0] * sine, signs[1] * sine
        diagonal = multiply(transpose(rotation), multiply(diagonal, rotation))
        vectors = multiply(vectors, rotation)
    inverse = [[1. / max(diagonal[row][row], .1) if row == column else 0.
                for column in range(3)] for row in range(3)]
    result = multiply(vectors, multiply(inverse, transpose(vectors)))
    trace = max(sum(result[i][i] for i in range(3)) / 3., 1e-8)
    residual = math.sqrt(sum(diagonal[row][column] ** 2 for row in range(3)
                             for column in range(3) if row != column))
    return [[value / trace for value in row] for row in result], residual


def error(left, right):
    return math.sqrt(sum((left[row][column] - right[row][column]) ** 2
                         for row in range(3) for column in range(3)))


def verify(project):
    cpu = (project / 'Source/ProjectAscend/Combat/Slime/SlimeTypes.h').read_text()
    gpu = (project / 'Plugins/AscendSlimeGPU/Shaders/SlimeReconstruction.usf').read_text()
    cpu_signs = (
        rotation_sign(cpu, r'J\.Set\(P,\s*Q,\s*(-?)Sin\)', 'CPU P,Q'),
        rotation_sign(cpu, r'J\.Set\(Q,\s*P,\s*(-?)Sin\)', 'CPU Q,P'))
    gpu_signs = (rotation_sign(gpu, r'Rotation\[P\]\[Q\]\s*=\s*(-?)S\s*;', 'GPU P,Q'),
                 rotation_sign(gpu, r'Rotation\[Q\]\[P\]\s*=\s*(-?)S\s*;', 'GPU Q,P'))
    matrices = [identity(), [[.2, .4, .1], [.4, 2., .25], [.1, .25, .8]],
                [[1., .5, 0.], [.5, 1., 0.], [0., 0., 1.]]]
    random_source = random.Random(1742)
    for _ in range(500):
        basis = [[random_source.uniform(-1., 1.) for _ in range(3)] for _ in range(3)]
        covariance = multiply(basis, transpose(basis))
        for i in range(3):
            covariance[i][i] += .01
        trace = sum(covariance[i][i] for i in range(3)) / 3.
        matrices.append([[value / trace for value in row] for row in covariance])
    fixed_errors, old_errors = [], []
    for covariance in matrices:
        expected, _ = kernel(covariance, cpu_signs, True)
        actual, _ = kernel(covariance, gpu_signs, False)
        legacy, _ = kernel(covariance, (-1., 1.), False)
        fixed_errors.append(error(expected, actual))
        old_errors.append(error(expected, legacy))
    assert max(fixed_errors) < 1e-6, 'GPU rotation no longer matches CPU column indexing: %.8g' % max(fixed_errors)
    assert sum(value > 1e-3 for value in old_errors) > 400, 'Test matrices failed to expose the historical regression.'

    # Cartesian products of these 1D sets give the full 27-cell splat neighbourhood.
    spatial_checks = 0
    for block in range(-30, 31):
        for local in range(4):
            cpu_cells = {block * 2 + x for x in range(-1, 3)
                         if max(0, x * 2 - 2) <= local < min(4, x * 2 + 4)}
            gpu_cells = {(block * 4 + local) // 2 + x for x in range(-1, 2)}
            assert cpu_cells == gpu_cells
            spatial_checks += 1
    for coord in range(-1024, 1025):
        assert set(range((coord - 2) // 4, (coord + 2) // 4 + 1)) == {
            (coord - 2) // 4, (coord - 2) // 4 + 1}
    return {'scope': 'Offline source-arithmetic parity; not an executed GPU readback or runtime acceptance.',
            'status': 'passed', 'matrix_count': len(matrices), 'cpu_rotation_signs': cpu_signs,
            'gpu_rotation_signs': gpu_signs,
            'fixed_gpu_vs_cpu_max_kernel_frobenius_error': max(fixed_errors),
            'old_gpu_vs_cpu_max_kernel_frobenius_error': max(old_errors),
            'old_gpu_vs_cpu_mean_kernel_frobenius_error': sum(old_errors) / len(old_errors),
            'old_matrices_error_above_0_001': sum(value > 1e-3 for value in old_errors),
            'cell_neighbour_enumeration_checks': spatial_checks, 'sparse_allocation_phase_checks': 2049,
            'example': {'covariance': matrices[1], 'cpu': kernel(matrices[1], cpu_signs, True),
                        'old_gpu': kernel(matrices[1], (-1., 1.), False),
                        'fixed_gpu': kernel(matrices[1], gpu_signs, False)}}


def main():
    project = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=project / 'Saved/SlimeGPUReconstructionParity.json')
    args = parser.parse_args()
    report = verify(project)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2), encoding='utf-8')
    print('PASS: %d matrices; max corrected kernel error %.3g; %d historical failures detected.' % (
        report['matrix_count'], report['fixed_gpu_vs_cpu_max_kernel_frobenius_error'],
        report['old_matrices_error_above_0_001']))
    print(args.output.resolve())


if __name__ == '__main__':
    main()
