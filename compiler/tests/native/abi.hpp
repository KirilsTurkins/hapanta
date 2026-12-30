#pragma once

#include <hapanta/native.hpp>
#include <cstring>

template <class T> using Kernel = void HAPANTA_CALL(const T*, const T*, T*, size_t);
template <class T> using Matrix = void HAPANTA_CALL(const T*, const T*, T*, const size_t*);
using Checked = hapanta_i32_map;
static_assert(std::is_same_v<Kernel<float>, hapanta_f32_map> &&
              std::is_same_v<Matrix<double>, hapanta_f64_matrix>);

extern "C" {
hapanta_f32_filter hapanta_CountF, hapanta_EqualF, hapanta_NotEqualF, hapanta_BelowF, hapanta_AtMostF,
    hapanta_AboveF, hapanta_AtLeastF;
hapanta_f64_filter hapanta_CountD, hapanta_EqualD, hapanta_NotEqualD, hapanta_BelowD, hapanta_AtMostD,
    hapanta_AboveD, hapanta_AtLeastD;
hapanta_i32_filter hapanta_CountI, hapanta_EqualI, hapanta_NotEqualI, hapanta_BelowI, hapanta_AtMostI,
    hapanta_AboveI, hapanta_AtLeastI;
hapanta_f32_iteration hapanta_Increment, hapanta_Relax, hapanta_Twin, hapanta_Reorder, hapanta_Retain;
hapanta_f32_iteration hapanta_Unchanged, hapanta_Roots, hapanta_Reciprocal, hapanta_Clipped, hapanta_Orbit;
hapanta_f64_iteration hapanta_RelaxD, hapanta_RetainD, hapanta_Toggle, hapanta_ResetD, hapanta_FlipD,
    hapanta_LowD, hapanta_HighD;
Kernel<float> hapanta_Lesser, hapanta_Greater, hapanta_Clip, hapanta_CappedGap, hapanta_DownScale;
Kernel<double> hapanta_LesserD, hapanta_GreaterD, hapanta_ClipD, hapanta_UpScaleD;
hapanta_f32_partition hp_partition_hapanta_Bias, hp_partition_hapanta_Length, hp_partition_hapanta_Scaled;
hapanta_f32_partition hp_partition_hapanta_Three, hp_partition_hapanta_Deviations;
hapanta_f64_partition hp_partition_hapanta_Four;
Kernel<float> hapanta_Bias, hapanta_Scaled, hapanta_Difference, hapanta_Contrast, hapanta_Length;
Kernel<float> hapanta_SquareSum, hapanta_ReverseGap, hapanta_Share, hapanta_Pressure;
Kernel<double> hapanta_Distance, hapanta_Offset, hapanta_Fraction, hapanta_SquareSumD;
Kernel<float> hapanta_Dot, hapanta_Energy, hapanta_PairDot, hapanta_PairEnergy, hapanta_Three;
Kernel<double> hapanta_Pair, hapanta_PairDotD, hapanta_Four;
Matrix<float> hapanta_Matrix;
Matrix<double> hapanta_MatrixD;
hapanta_f32_axis hapanta_DotRows, hapanta_GapRows, hapanta_ReverseRows, hapanta_RatioRows, hapanta_AddRows;
hapanta_f64_axis hapanta_DotRowsD, hapanta_GapRowsD, hapanta_ReverseRowsD, hapanta_RatioRowsD,
    hapanta_AddRowsD;
hapanta_f32_axis hapanta_Rows, hapanta_NormRows;
hapanta_f64_axis hapanta_RowsD, hapanta_NormRowsD;
hapanta_f32_axis hapanta_Columns, hapanta_DotColumns, hapanta_Running, hapanta_RunningWide;
hapanta_f64_axis hapanta_ColumnsD, hapanta_GapColumnsD, hapanta_RunningD;
Kernel<float> hapanta_Deviations, hapanta_DivideBy, hapanta_DeviationsTotal, hapanta_DeviationsTree;
Kernel<double> hapanta_DeviationsD, hapanta_DivideByD, hapanta_DeviationsTotalD, hapanta_DeviationsTreeD;
hapanta_f32_extreme hapanta_Minimum, hapanta_Maximum, hapanta_Peak, hapanta_LeastError, hapanta_Highest,
    hapanta_PeakWide;
hapanta_f64_extreme hapanta_MinimumD, hapanta_MaximumD, hapanta_PeakD, hapanta_LeastErrorD, hapanta_HighestD;
Checked hapanta_FloorI, hapanta_CeilingI, hapanta_AbsI, hapanta_SignI;
Checked hapanta_BitsI, hapanta_LimitedI, hapanta_BlendI;
Checked hapanta_PairSquares, hapanta_CheckedChain;
Checked hapanta_TotalI, hapanta_RunningI;
Checked hapanta_Add, hapanta_Sub, hapanta_Mul, hapanta_SquareInt, hapanta_TimesPlus, hapanta_Neg,
    hapanta_Double, hapanta_Step, hapanta_Compound;
}
inline void host_check() {
    if (!hap::native::compatible())
        throw std::runtime_error("profile rejected by the public header");
    const auto* descriptor = hapanta_requirements();
    auto host = hap::host::inspect();
    uint64_t mask = 0;
    std::memcpy(&mask, descriptor + 8, 8);
    if (std::memcmp(descriptor, "HAP7", 4) || descriptor[4] != 1 || !hap::receipt::verify(descriptor) ||
        mask != host.mask || descriptor[6] > unsigned(host.features.avx) || descriptor[7] > 31 ||
        ((descriptor[7] & 1) && !host.features.avx2) || ((descriptor[7] & 2) && !host.features.avx512f) ||
        ((descriptor[7] & 4) && !host.features.avx512vl) || ((descriptor[7] & 8) && !host.features.fma) ||
        ((descriptor[7] & 16) && !host.features.popcnt))
        throw std::runtime_error("invalid target descriptor");
    _mm_setcsr(0x1f80);
}
